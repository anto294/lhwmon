#include "GpuStress.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QMutexLocker>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
#include <QThread>
#include <algorithm>
#include <cmath>
#include <vector>

#include "Stress.h"

class GpuStress::Thread : public QThread {
 public:
  explicit Thread(GpuStress* owner) : owner_(owner) {}

 protected:
  void run() override { owner_->render(); }

 private:
  GpuStress* owner_;
};

namespace {

constexpr int kSize = 1024;     // the picture drawn, in pixels
constexpr int kProbe = 32;      // the corner read back to check it
constexpr int kMaxLoop = 4096;  // the shader's iteration cap (GLSL ES 1.00 wants a constant)
constexpr double kTargetMs = 15;
// The memory test's blocks: one 2048 x 2048 texture of 4-byte pixels each.
constexpr int kBlockSide = 2048;
constexpr size_t kBlockWords = size_t{kBlockSide} * kBlockSide * 4 / sizeof(uint64_t);
constexpr quint64 kBlockBytes = kBlockWords * sizeof(uint64_t);
constexpr GLenum kRgba8 = 0x8058;  // GL_RGBA8: not in the OpenGL ES 2 headers

const char* kVertex = R"(
attribute vec2 position;
varying vec2 uv;
void main() {
  uv = position * 0.5 + 0.5;
  gl_Position = vec4(position, 0.0, 1.0);
}
)";

// Trigonometry and multiply-adds on every pixel; the loop count is tuned so
// one draw takes about kTargetMs.
const char* kFragment = R"(
uniform int iterations;
varying vec2 uv;
void main() {
  vec2 p = uv * 2.0 - 1.0;
  vec4 acc = vec4(0.0);
  for (int i = 0; i < 4096; i++) {
    if (i >= iterations) break;
    p = vec2(sin(p.x * 1.31 + p.y), cos(p.y * 1.73 - p.x)) * 1.01;
    acc += vec4(p, p.x * p.y, dot(p, p));
  }
  gl_FragColor = fract(acc * 0.0137);
}
)";

}  // namespace

GpuStress::GpuStress(QObject* parent) : QObject(parent) {}

GpuStress::~GpuStress() { stop(); }

bool GpuStress::running() const { return thread_ && thread_->isRunning(); }

QString GpuStress::renderer() const {
  const QMutexLocker lock(&mutex_);
  return renderer_;
}

bool GpuStress::start(bool shader, quint64 memoryBytes, QString* error) {
  stop();
  shader_ = shader;
  memoryWanted_ = memoryBytes;
  context_ = std::make_unique<QOpenGLContext>();
  if (!context_->create()) {
    context_.reset();
    if (error) *error = tr("OpenGL is not available");
    return false;
  }
  surface_ = std::make_unique<QOffscreenSurface>();
  surface_->setFormat(context_->format());
  surface_->create();
  if (!surface_->isValid()) {
    surface_.reset();
    context_.reset();
    if (error) *error = tr("no off-screen surface for OpenGL");
    return false;
  }
  frames_ = 0;
  errors_ = 0;
  memoryBytes_ = memoryBlocks_ = memoryErrors_ = 0;
  stop_ = false;
  {
    const QMutexLocker lock(&mutex_);
    renderer_.clear();
  }
  thread_ = std::make_unique<Thread>(this);
  context_->moveToThread(thread_.get());
  thread_->start(QThread::LowPriority);
  return true;
}

void GpuStress::stop() {
  stop_ = true;
  if (thread_) {
    thread_->wait();
    thread_.reset();
  }
  // render() handed the context back to this thread before ending.
  context_.reset();
  surface_.reset();
}

void GpuStress::render() {
  QOpenGLContext* ctx = context_.get();
  const auto finish = [ctx] { ctx->moveToThread(QCoreApplication::instance()->thread()); };
  const auto fail = [this, &finish](const QString& reason) {
    finish();
    emit failed(reason);
  };
  if (!ctx->makeCurrent(surface_.get())) {
    fail(tr("the OpenGL context could not be used"));
    return;
  }
  QOpenGLFunctions* gl = ctx->functions();
  {
    const QMutexLocker lock(&mutex_);
    renderer_ = QString::fromLatin1(reinterpret_cast<const char*>(gl->glGetString(GL_RENDERER)));
  }

  // GLSL 1.20 on desktop OpenGL, GLSL ES 1.00 on OpenGL ES: the bodies are
  // the same, only the header differs.
  const QByteArray header = ctx->isOpenGLES() ? QByteArrayLiteral("#version 100\nprecision highp float;\n")
                                              : QByteArrayLiteral("#version 120\n");
  const auto compile = [gl, &header](GLenum type, const char* body) -> GLuint {
    const GLuint s = gl->glCreateShader(type);
    const QByteArray source = header + body;
    const char* text = source.constData();
    gl->glShaderSource(s, 1, &text, nullptr);
    gl->glCompileShader(s);
    GLint ok = 0;
    gl->glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
      gl->glDeleteShader(s);
      return 0;
    }
    return s;
  };
  const GLuint vs = compile(GL_VERTEX_SHADER, kVertex);
  const GLuint fs = compile(GL_FRAGMENT_SHADER, kFragment);
  const GLuint program = gl->glCreateProgram();
  GLint linked = 0;
  if (vs && fs) {
    gl->glAttachShader(program, vs);
    gl->glAttachShader(program, fs);
    gl->glBindAttribLocation(program, 0, "position");
    gl->glLinkProgram(program);
    gl->glGetProgramiv(program, GL_LINK_STATUS, &linked);
  }
  if (vs) gl->glDeleteShader(vs);
  if (fs) gl->glDeleteShader(fs);

  GLuint texture = 0;
  GLuint fbo = 0;
  GLuint vbo = 0;
  std::vector<GLuint> blocks;
  GLuint blockFbo = 0;
  const auto cleanup = [&] {
    if (blockFbo) gl->glDeleteFramebuffers(1, &blockFbo);
    if (!blocks.empty()) gl->glDeleteTextures(static_cast<GLsizei>(blocks.size()), blocks.data());
    if (vbo) gl->glDeleteBuffers(1, &vbo);
    if (fbo) gl->glDeleteFramebuffers(1, &fbo);
    if (texture) gl->glDeleteTextures(1, &texture);
    gl->glDeleteProgram(program);
    ctx->doneCurrent();
  };
  if (!linked) {
    cleanup();
    fail(tr("the test shader did not compile"));
    return;
  }

  gl->glGenTextures(1, &texture);
  gl->glBindTexture(GL_TEXTURE_2D, texture);
  gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kSize, kSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  gl->glGenFramebuffers(1, &fbo);
  gl->glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
  if (gl->glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
    cleanup();
    fail(tr("no off-screen frame buffer"));
    return;
  }
  static const GLfloat quad[] = {-1, -1, 1, -1, -1, 1, -1, 1, 1, -1, 1, 1};
  gl->glGenBuffers(1, &vbo);
  gl->glBindBuffer(GL_ARRAY_BUFFER, vbo);
  gl->glBufferData(GL_ARRAY_BUFFER, sizeof quad, quad, GL_STATIC_DRAW);
  gl->glViewport(0, 0, kSize, kSize);
  gl->glUseProgram(program);
  gl->glEnableVertexAttribArray(0);
  gl->glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
  const GLint iterationsAt = gl->glGetUniformLocation(program, "iterations");

  QElapsedTimer timer;
  const auto draw = [&](int iterations) {
    gl->glUniform1i(iterationsAt, iterations);
    gl->glDrawArrays(GL_TRIANGLES, 0, 6);
    gl->glFinish();
  };
  const auto probe = [&] {
    std::vector<unsigned char> pixels(static_cast<size_t>(kProbe) * kProbe * 4);
    gl->glReadPixels(0, 0, kProbe, kProbe, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    return pixels;
  };

  // Size the work: double the loop until one draw takes the target time;
  // a GPU fast even at the cap draws several times per frame instead.
  int iterations = 16;
  int draws = 1;
  std::vector<unsigned char> reference;
  if (shader_) {
    double ms = 0;
    while (!stop_) {
      timer.start();
      draw(iterations);
      ms = static_cast<double>(timer.nsecsElapsed()) / 1e6;
      if (ms >= kTargetMs || iterations >= kMaxLoop) break;
      iterations = std::min(iterations * 2, kMaxLoop);
    }
    if (ms > 0 && ms < kTargetMs) draws = std::clamp(static_cast<int>(std::ceil(kTargetMs / ms)), 1, 64);
    // The reference: two frames that agree.
    reference = probe();
    draw(iterations);
    if (probe() != reference) errors_++;
  }

  // Memory: take blocks until the share is reached or the driver says no.
  std::vector<uint64_t> words;
  if (memoryWanted_ >= kBlockBytes) {
    words.resize(kBlockWords);
    for (int i = 0; i < 16 && gl->glGetError() != GL_NO_ERROR; i++) {
    }
    const GLint format = ctx->isOpenGLES() ? static_cast<GLint>(GL_RGBA) : static_cast<GLint>(kRgba8);
    while (!stop_ && (blocks.size() + 1) * kBlockBytes <= memoryWanted_) {
      GLuint block = 0;
      gl->glGenTextures(1, &block);
      gl->glBindTexture(GL_TEXTURE_2D, block);
      gl->glTexImage2D(GL_TEXTURE_2D, 0, format, kBlockSide, kBlockSide, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
      gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
      gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
      if (gl->glGetError() != GL_NO_ERROR) {
        gl->glDeleteTextures(1, &block);
        break;
      }
      blocks.push_back(block);
    }
    memoryBytes_ = blocks.size() * kBlockBytes;
    gl->glGenFramebuffers(1, &blockFbo);
  }
  if (!shader_ && blocks.empty()) {
    const bool stopping = stop_;
    cleanup();
    if (stopping)
      finish();
    else
      fail(tr("the driver gave no graphics memory to test"));
    return;
  }

  // One block of memory after each frame: all of them written, then all
  // read back, so each word waits a whole round in the card's memory.
  uint64_t round = 1;
  size_t at = 0;
  bool writing = true;
  const auto memoryStep = [&] {
    const uint64_t seed = (round << 20) ^ at;
    if (writing) {
      lhw::fillPattern(words.data(), words.size(), seed);
      gl->glBindTexture(GL_TEXTURE_2D, blocks[at]);
      gl->glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kBlockSide, kBlockSide, GL_RGBA, GL_UNSIGNED_BYTE, words.data());
      gl->glFinish();
    } else {
      gl->glBindFramebuffer(GL_FRAMEBUFFER, blockFbo);
      gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, blocks[at], 0);
      if (gl->glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
        gl->glReadPixels(0, 0, kBlockSide, kBlockSide, GL_RGBA, GL_UNSIGNED_BYTE, words.data());
        if (gl->glGetError() == GL_NO_ERROR) {
          memoryErrors_ += lhw::verifyPattern(words.data(), words.size(), seed);
          memoryBlocks_++;
        }
      }
      gl->glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    }
    if (++at == blocks.size()) {
      at = 0;
      if (!writing) round++;
      writing = !writing;
    }
  };

  int frame = 0;
  while (!stop_) {
    if (shader_) {
      for (int d = 0; d < draws && !stop_; d++) draw(iterations);
      frames_++;
      if (++frame % 8 == 0 && probe() != reference) errors_++;
    }
    if (!blocks.empty() && !stop_) memoryStep();
  }
  cleanup();
  finish();
}
