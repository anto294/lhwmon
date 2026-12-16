#pragma once

#include <QMutex>
#include <QObject>
#include <QString>
#include <atomic>
#include <memory>

class QOffscreenSurface;
class QOpenGLContext;

// The graphics part of the stability test: an off-screen OpenGL context
// that draws a heavy fragment shader as fast as the GPU allows, on a thread
// of its own. Like the processor loads it checks its work: a corner of the
// picture is read back now and then and must match the first frame, so a
// GPU that renders wrong (overclock, overheating memory) counts errors.
//
// It can also test the card's memory: a share of it is filled with a
// changing pattern, read back and compared word by word.
//
// Each draw is sized to take about 15 ms, which keeps the desktop
// responsive enough and stays far from the drivers' hang timeouts.
class GpuStress : public QObject {
  Q_OBJECT
 public:
  explicit GpuStress(QObject* parent = nullptr);
  ~GpuStress() override;

  // Call on the UI thread. False with `error` when there is no OpenGL.
  // `shader`: the heavy drawing; `memoryBytes`: how much of the card's
  // memory to test, 0 for none (less is used when the driver gives less).
  bool start(bool shader, quint64 memoryBytes, QString* error);
  void stop();
  bool running() const;

  quint64 frames() const { return frames_; }
  quint64 errors() const { return errors_; }
  // The memory test: bytes held, blocks checked, words read back wrong.
  quint64 memoryBytes() const { return memoryBytes_; }
  quint64 memoryBlocks() const { return memoryBlocks_; }
  quint64 memoryErrors() const { return memoryErrors_; }
  // GL_RENDERER of the context ("NVIDIA GeForce RTX 3060/PCIe/SSE2"),
  // once the render thread has started.
  QString renderer() const;

 signals:
  // From the render thread (queued): the test could not go on.
  void failed(const QString& reason);

 private:
  class Thread;
  friend class Thread;
  void render();

  std::unique_ptr<QOffscreenSurface> surface_;
  std::unique_ptr<QOpenGLContext> context_;
  std::unique_ptr<Thread> thread_;
  std::atomic<bool> stop_{false};
  std::atomic<quint64> frames_{0};
  std::atomic<quint64> errors_{0};
  bool shader_ = true;  // fixed before the thread starts, like the next one
  quint64 memoryWanted_ = 0;
  std::atomic<quint64> memoryBytes_{0};
  std::atomic<quint64> memoryBlocks_{0};
  std::atomic<quint64> memoryErrors_{0};
  mutable QMutex mutex_;
  QString renderer_;
};
