#include "MonitorTestPage.h"

#include <QComboBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHash>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>
#include <algorithm>
#include <cmath>

#include "Format.h"
#include "MonitorTest.h"
#include "Theme.h"

namespace {

QString pid(int index) { return QString::fromLatin1(lhw::monitorPatterns()[static_cast<size_t>(index)].id); }

QColor gray(int level) { return {level, level, level}; }

void setPixelFont(QPainter& p, double px, bool bold = false) {
  QFont f = p.font();
  f.setPixelSize(std::max(6, static_cast<int>(std::lround(px))));
  f.setBold(bold);
  p.setFont(f);
}

// A row of labelled squares of the given levels on a background.
void levelSquares(QPainter& p, QSize s, const std::vector<int>& levels, int background, const QColor& text,
                  double dpr) {
  p.fillRect(QRect(QPoint(0, 0), s), gray(background));
  const int perRow = 8;
  const int rows = static_cast<int>((levels.size() + perRow - 1) / perRow);
  const int side = std::min(s.width() / (perRow + 2), s.height() / (rows * 2 + 2));
  const int gap = side / 4;
  const int totalW = perRow * side + (perRow - 1) * gap;
  const int totalH = rows * (side + gap * 3);
  const int x0 = (s.width() - totalW) / 2;
  const int y0 = (s.height() - totalH) / 2;
  setPixelFont(p, 14 * dpr);
  p.setPen(text);
  for (size_t i = 0; i < levels.size(); i++) {
    const int col = static_cast<int>(i) % perRow;
    const int row = static_cast<int>(i) / perRow;
    const QRect r(x0 + col * (side + gap), y0 + row * (side + gap * 3), side, side);
    p.fillRect(r, gray(levels[i]));
    p.drawText(QRect(r.left(), r.bottom() + 1, side, gap * 2), Qt::AlignCenter, QString::number(levels[i]));
  }
}

void ramp(QPainter& p, const QRect& r, int steps, bool red, bool green, bool blue) {
  for (int x = 0; x < r.width(); x++) {
    const int v = lhw::rampLevel(x, r.width(), steps);
    p.fillRect(QRect(r.left() + x, r.top(), 1, r.height()), QColor(red ? v : 0, green ? v : 0, blue ? v : 0));
  }
}

}  // namespace

// ---- PatternWindow ---------------------------------------------------------

PatternWindow::PatternWindow(QScreen* screen, int pattern) : QWidget(nullptr) {
  setAttribute(Qt::WA_DeleteOnClose);
  setAttribute(Qt::WA_OpaquePaintEvent);
  setWindowFlag(Qt::FramelessWindowHint);
  setWindowTitle(tr("Monitor test"));
  setMouseTracking(true);
  setCursor(Qt::BlankCursor);
  hintTimer_ = new QTimer(this);
  hintTimer_->setSingleShot(true);
  hintTimer_->setInterval(4000);
  connect(hintTimer_, &QTimer::timeout, this, [this] {
    hintVisible_ = false;
    setCursor(Qt::BlankCursor);
    update();
  });
  // The screen is chosen before the window first shows.
  winId();
  if (screen && windowHandle()) windowHandle()->setScreen(screen);
  if (screen) setGeometry(screen->geometry());
  clock_.start();
  setPattern(pattern);
}

void PatternWindow::setPattern(int index) {
  const int n = static_cast<int>(lhw::monitorPatterns().size());
  pattern_ = ((index % n) + n) % n;
  cache_ = QImage();
  frames_.clear();
  showHint();
  update();
}

void PatternWindow::showHint() {
  hintVisible_ = hintWanted_;
  hintTimer_->start();
  update();
}

void PatternWindow::resizeEvent(QResizeEvent* e) {
  cache_ = QImage();
  QWidget::resizeEvent(e);
}

void PatternWindow::keyPressEvent(QKeyEvent* e) {
  switch (e->key()) {
    case Qt::Key_Right:
    case Qt::Key_Space:
    case Qt::Key_PageDown:
    case Qt::Key_Down:
    case Qt::Key_Return:
    case Qt::Key_Enter:
      setPattern(pattern_ + 1);
      break;
    case Qt::Key_Left:
    case Qt::Key_Backspace:
    case Qt::Key_PageUp:
    case Qt::Key_Up:
      setPattern(pattern_ - 1);
      break;
    case Qt::Key_Home:
      setPattern(0);
      break;
    case Qt::Key_H:
      hintWanted_ = !hintWanted_;
      showHint();
      break;
    case Qt::Key_Escape:
    case Qt::Key_Q:
      close();
      break;
    default:
      QWidget::keyPressEvent(e);
  }
}

void PatternWindow::mousePressEvent(QMouseEvent* e) {
  if (e->button() == Qt::LeftButton) setPattern(pattern_ + 1);
  if (e->button() == Qt::RightButton) setPattern(pattern_ - 1);
}

void PatternWindow::mouseMoveEvent(QMouseEvent* e) {
  unsetCursor();
  showHint();
  QWidget::mouseMoveEvent(e);
}

QImage PatternWindow::render(const QString& id, QSize s, double dpr) {
  QImage img(s, QImage::Format_RGB32);
  img.fill(Qt::black);
  QPainter p(&img);
  const int w = s.width();
  const int h = s.height();
  const QRect all(0, 0, w, h);

  if (id == QLatin1String("black-level")) {
    levelSquares(p, s, lhw::blackSteps(), 0, gray(110), dpr);
  } else if (id == QLatin1String("white-level")) {
    levelSquares(p, s, lhw::whiteSteps(), 255, gray(140), dpr);
  } else if (id == QLatin1String("gamma")) {
    // Stripes of black and white lines one pixel high around a solid patch
    // of the grey they average to at each gamma.
    const double gammas[] = {1.8, 2.0, 2.2, 2.4, 2.6};
    const int n = 5;
    const int colW = w / (n + 1);
    const int gap = colW / n;
    const int x0 = (w - n * colW - (n - 1) * gap) / 2;
    const int top = h / 5;
    const int height = h * 3 / 5;
    setPixelFont(p, 22 * dpr, true);
    for (int i = 0; i < n; i++) {
      const QRect r(x0 + i * (colW + gap), top, colW, height);
      for (int y = r.top(); y <= r.bottom(); y++) p.fillRect(QRect(r.left(), y, r.width(), 1), gray(y % 2 ? 255 : 0));
      const QRect patch = r.adjusted(colW / 4, height / 4, -colW / 4, -height / 4);
      p.fillRect(patch, gray(lhw::gammaGray(gammas[i])));
      p.setPen(gray(200));
      p.drawText(QRect(r.left(), r.top() - static_cast<int>(48 * dpr), r.width(), static_cast<int>(40 * dpr)),
                 Qt::AlignHCenter | Qt::AlignBottom, QString::number(gammas[i], 'f', 1));
    }
  } else if (id == QLatin1String("gray-ramp")) {
    const int steps[] = {0, 64, 32, 16};
    for (int i = 0; i < 4; i++) ramp(p, QRect(0, h * i / 4, w, h / 4 + 1), steps[i], true, true, true);
  } else if (id == QLatin1String("sharpness")) {
    const QRect q[] = {{0, 0, w / 2, h / 2},
                       {w / 2, 0, w - w / 2, h / 2},
                       {0, h / 2, w / 2, h - h / 2},
                       {w / 2, h / 2, w - w / 2, h - h / 2}};
    for (int y = q[0].top(); y <= q[0].bottom(); y++)
      for (int x = q[0].left(); x <= q[0].right(); x += 2) img.setPixel(x, y, 0xffffffffU);
    for (int y = q[1].top(); y <= q[1].bottom(); y += 2) p.fillRect(QRect(q[1].left(), y, q[1].width(), 1), Qt::white);
    for (int y = q[2].top(); y <= q[2].bottom(); y++)
      for (int x = q[2].left() + (y % 2); x <= q[2].right(); x += 2) img.setPixel(x, y, 0xffffffffU);
    for (int y = q[3].top(); y <= q[3].bottom(); y++)
      for (int x = q[3].left(); x <= q[3].right(); x++)
        if (((x / 2) + (y / 2)) % 2) img.setPixel(x, y, 0xffffffffU);
    // Text of shrinking size in the middle.
    const QRect box(w / 4, h / 2 - h / 5, w / 2, h * 2 / 5);
    p.fillRect(box, Qt::white);
    p.setPen(Qt::black);
    int y = box.top() + static_cast<int>(10 * dpr);
    for (int px : {20, 16, 13, 11, 9, 8}) {
      setPixelFont(p, px * dpr);
      const int lineH = static_cast<int>(px * dpr * 1.5);
      p.drawText(QRect(box.left() + 10, y, box.width() - 20, lineH), Qt::AlignLeft | Qt::AlignVCenter,
                 QStringLiteral("%1 px  Sphinx of black quartz, judge my vow 0123456789").arg(px));
      y += lineH;
    }
  } else if (id == QLatin1String("grid")) {
    const int step = lhw::gridStep(w, h);
    p.setPen(gray(160));
    for (int x = 0; x < w; x += step) p.fillRect(QRect(x, 0, 1, h), gray(160));
    for (int y = 0; y < h; y += step) p.fillRect(QRect(0, y, w, 1), gray(160));
    p.fillRect(QRect(w - 1, 0, 1, h), gray(160));
    p.fillRect(QRect(0, h - 1, w, 1), gray(160));
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(Qt::white, std::max(1.0, dpr)));
    const double d = h * 0.9;
    p.drawEllipse(QRectF((w - d) / 2, (h - d) / 2, d, d));
    const double c = h / 4.0;
    for (const QPointF& at :
         {QPointF(c / 2, c / 2), QPointF(w - c / 2, c / 2), QPointF(c / 2, h - c / 2), QPointF(w - c / 2, h - c / 2)})
      p.drawEllipse(at, c / 2 - 2, c / 2 - 2);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.fillRect(QRect(w / 2 - step / 2, h / 2, step, 1), Qt::white);
    p.fillRect(QRect(w / 2, h / 2 - step / 2, 1, step), Qt::white);
    setPixelFont(p, 18 * dpr, true);
    p.setPen(Qt::white);
    p.drawText(QRect(0, h / 2 + step / 2, w, static_cast<int>(40 * dpr)), Qt::AlignCenter,
               QStringLiteral("%1 × %2").arg(w).arg(h));
  } else if (id == QLatin1String("edges")) {
    p.fillRect(all, gray(24));
    const QColor rings[] = {Qt::white, Qt::red, Qt::green, Qt::blue, Qt::white};
    for (int i = 0; i < 5; i++) {
      const int at = i * 2;
      p.fillRect(QRect(at, at, w - 2 * at, 1), rings[i]);
      p.fillRect(QRect(at, h - 1 - at, w - 2 * at, 1), rings[i]);
      p.fillRect(QRect(at, at, 1, h - 2 * at), rings[i]);
      p.fillRect(QRect(w - 1 - at, at, 1, h - 2 * at), rings[i]);
    }
    // Marks every 10 pixels inward from each edge, to read how much is cut.
    for (int k = 10; k <= 50; k += 10) {
      const int len = k % 50 == 0 ? 40 : 20;
      p.fillRect(QRect(k, h / 2 - len / 2, 1, len), Qt::yellow);
      p.fillRect(QRect(w - 1 - k, h / 2 - len / 2, 1, len), Qt::yellow);
      p.fillRect(QRect(w / 2 - len / 2, k, len, 1), Qt::yellow);
      p.fillRect(QRect(w / 2 - len / 2, h - 1 - k, len, 1), Qt::yellow);
    }
  } else if (id == QLatin1String("bars")) {
    const auto bars = lhw::colourBars();
    const int n = static_cast<int>(bars.size());
    for (int i = 0; i < n; i++) {
      const auto& b = bars[static_cast<size_t>(i)];
      p.fillRect(QRect(w * i / n, 0, w * (i + 1) / n - w * i / n, h * 2 / 3), QColor(b.r, b.g, b.b));
    }
    const QColor full[] = {Qt::white, Qt::red, Qt::green, Qt::blue, Qt::cyan, Qt::magenta, Qt::yellow, Qt::black};
    for (int i = 0; i < 8; i++) p.fillRect(QRect(w * i / 8, h * 2 / 3, w * (i + 1) / 8 - w * i / 8, h / 6), full[i]);
    ramp(p, QRect(0, h * 5 / 6, w, h - h * 5 / 6), 0, true, true, true);
  } else if (id == QLatin1String("color-ramps")) {
    const bool rgb[][3] = {{true, false, false}, {false, true, false}, {false, false, true}, {true, true, true}};
    for (int i = 0; i < 4; i++) ramp(p, QRect(0, h * i / 4, w, h / 4 + 1), 0, rgb[i][0], rgb[i][1], rgb[i][2]);
  } else if (id == QLatin1String("motion")) {
    p.fillRect(all, gray(40));
  } else {
    static const QHash<QString, QColor> solids = {
        {QStringLiteral("white"), Qt::white},     {QStringLiteral("black"), Qt::black},
        {QStringLiteral("red"), Qt::red},         {QStringLiteral("green"), Qt::green},
        {QStringLiteral("blue"), Qt::blue},       {QStringLiteral("cyan"), Qt::cyan},
        {QStringLiteral("magenta"), Qt::magenta}, {QStringLiteral("yellow"), Qt::yellow},
        {QStringLiteral("gray"), gray(128)}};
    p.fillRect(all, solids.value(id, Qt::black));
  }
  p.end();
  img.setDevicePixelRatio(dpr);
  return img;
}

void PatternWindow::paintMotion(QPainter& p, QSize s) {
  // Three blocks crossing the screen at different speeds, in device pixels.
  const double t = static_cast<double>(clock_.nsecsElapsed()) / 1e9;
  frames_.push_back(t);
  if (frames_.size() > 2000) frames_.erase(frames_.begin(), frames_.begin() + 1000);
  const int w = s.width();
  const int h = s.height();
  const int block = std::max(16, h / 12);
  const double speeds[] = {w / 4.0, w / 2.0, static_cast<double>(w)};  // a quarter, half, a whole width a second
  for (int i = 0; i < 3; i++) {
    const int laneY = h * (i + 1) / 4 - block / 2;
    p.fillRect(QRect(0, laneY - 2, w, block + 4), gray(24));
    const int x = static_cast<int>(std::fmod(t * speeds[i], static_cast<double>(w + block))) - block;
    p.fillRect(QRect(x, laneY, block, block), Qt::white);
    p.fillRect(QRect(x + block / 4, laneY + block / 4, block / 2, block / 2), gray(40));
  }
  update();  // next frame as soon as the screen takes one
}

void PatternWindow::paintHint(QPainter& p) {
  const QString id = pid(pattern_);
  const int n = static_cast<int>(lhw::monitorPatterns().size());
  QString line1 = QStringLiteral("%1 / %2 · %3").arg(pattern_ + 1).arg(n).arg(MonitorTestPage::patternName(id));
  QString hint = MonitorTestPage::patternHint(id);
  if (id == QLatin1String("motion")) {
    const double fps = lhw::frameRate(frames_);
    const double hz = screen() ? screen()->refreshRate() : 0;
    hint += QLatin1Char(' ') + tr("Frames shown: %1 a second; the screen runs at %2 Hz.")
                                   .arg(fps > 0 ? fmt::number(fps, 0) : QStringLiteral("…"), fmt::number(hz, 0));
  }
  const QString keys = tr("→ or click: next · ←: back · H: hide this line · Esc: close");
  QFont f = font();
  f.setPixelSize(15);
  p.setFont(f);
  const int maxW = std::min(width() - 40, 900);
  const QFontMetrics fm(f);
  const QRect r1 = fm.boundingRect(QRect(0, 0, maxW, 1000), Qt::TextWordWrap, hint);
  const int boxW = std::min(maxW, std::max({r1.width(), fm.horizontalAdvance(line1), fm.horizontalAdvance(keys)})) + 32;
  const int boxH = fm.height() * 2 + r1.height() + 36;
  const QRect box((width() - boxW) / 2, height() - boxH - 30, boxW, boxH);
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(QColor(255, 255, 255, 60));
  p.setBrush(QColor(16, 18, 22, 225));
  p.drawRoundedRect(box, 10, 10);
  const QRect in = box.adjusted(16, 12, -16, -12);
  QFont bold = f;
  bold.setBold(true);
  p.setFont(bold);
  p.setPen(QColor(240, 240, 240));
  p.drawText(QRect(in.left(), in.top(), in.width(), fm.height()), Qt::AlignLeft, line1);
  p.setFont(f);
  p.setPen(QColor(200, 200, 200));
  p.drawText(QRect(in.left(), in.top() + fm.height() + 6, in.width(), r1.height()), Qt::TextWordWrap, hint);
  p.setPen(QColor(140, 140, 140));
  p.drawText(QRect(in.left(), in.bottom() - fm.height(), in.width(), fm.height()), Qt::AlignLeft, keys);
}

void PatternWindow::paintEvent(QPaintEvent*) {
  QPainter p(this);
  const double dpr = devicePixelRatioF();
  const QSize device(static_cast<int>(std::lround(width() * dpr)), static_cast<int>(std::lround(height() * dpr)));
  const QString id = pid(pattern_);
  if (cache_.isNull() || cache_.size() != device) cache_ = render(id, device, dpr);
  p.drawImage(QPointF(0, 0), cache_);
  if (id == QLatin1String("motion")) {
    // Blocks in device pixels: unscale the painter for them.
    p.save();
    p.scale(1 / dpr, 1 / dpr);
    paintMotion(p, device);
    p.restore();
  }
  if (hintVisible_) paintHint(p);
}

// ---- MonitorTestPage -------------------------------------------------------

MonitorTestPage::MonitorTestPage(const SystemProfile& profile, QWidget* parent) : QWidget(parent), profile_(profile) {
  const auto& c = theme::colors();
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);

  auto* card = new SectionCard(QStringLiteral("display"), tr("Monitor test"));
  auto* intro =
      new QLabel(tr("Full-screen patterns to set brightness, contrast and gamma, check the picture's "
                    "geometry and sharpness, and look for dead or stuck pixels, uneven backlight and "
                    "smeared motion. Let the monitor warm up for a few minutes first, and look straight "
                    "at it from where you usually sit."));
  intro->setWordWrap(true);
  intro->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  card->body()->addWidget(intro);

  auto* row = new QHBoxLayout;
  row->setSpacing(10);
  auto* screenLabel = new QLabel(tr("Screen"));
  screenLabel->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  row->addWidget(screenLabel);
  screenBox_ = new QComboBox;
  screenBox_->setMinimumWidth(320);
  connect(screenBox_, &QComboBox::currentIndexChanged, this, [this] {
    QSettings().setValue(QStringLiteral("monitortest/screen"), screenBox_->currentData());
    updateDetails();
  });
  row->addWidget(screenBox_);
  row->addStretch(1);
  start_ = new QPushButton(tr("Start"));
  start_->setObjectName(QStringLiteral("Primary"));
  start_->setCursor(Qt::PointingHandCursor);
  start_->setMinimumWidth(120);
  connect(start_, &QPushButton::clicked, this, [this] { start(std::max(0, list_->currentRow())); });
  row->addWidget(start_);
  card->body()->addLayout(row);
  details_ = new QLabel;
  details_->setWordWrap(true);
  details_->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  card->body()->addWidget(details_);
  v->addWidget(card);

  auto* patterns = new SectionCard(QStringLiteral("layers"), tr("Patterns"));
  auto* help =
      new QLabel(tr("Start opens the selected pattern; double-click one to open it directly. In the "
                    "pattern, → or a click goes to the next, ← back, H hides the help line, Esc closes."));
  help->setWordWrap(true);
  help->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  patterns->body()->addWidget(help);
  list_ = new QListWidget;
  list_->setMinimumHeight(420);
  list_->setWordWrap(true);
  const QString groups[] = {tr("Calibration"), tr("Geometry"), tr("Colour"), tr("Motion")};
  for (const auto& spec : lhw::monitorPatterns()) {
    const QString id = QString::fromLatin1(spec.id);
    auto* item = new QListWidgetItem(groups[static_cast<int>(spec.group)] + QStringLiteral(" · ") + patternName(id));
    item->setToolTip(patternHint(id));
    list_->addItem(item);
  }
  list_->setCurrentRow(0);
  connect(list_, &QListWidget::itemDoubleClicked, this, [this] { start(list_->currentRow()); });
  patterns->body()->addWidget(list_);
  auto* hint = new QLabel;
  hint->setWordWrap(true);
  hint->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  connect(list_, &QListWidget::currentRowChanged, this,
          [hint](int row) { hint->setText(row >= 0 ? patternHint(pid(row)) : QString()); });
  hint->setText(patternHint(pid(0)));
  patterns->body()->addWidget(hint);
  v->addWidget(patterns);
  v->addStretch(1);

  fillScreens();
  connect(qApp, &QGuiApplication::screenAdded, this, &MonitorTestPage::fillScreens);
  connect(qApp, &QGuiApplication::screenRemoved, this, &MonitorTestPage::fillScreens);
}

QString MonitorTestPage::patternName(const QString& id) {
  static const QHash<QString, const char*> names = {
      {QStringLiteral("black-level"), QT_TR_NOOP("Black level")},
      {QStringLiteral("white-level"), QT_TR_NOOP("White level")},
      {QStringLiteral("gamma"), QT_TR_NOOP("Gamma")},
      {QStringLiteral("gray-ramp"), QT_TR_NOOP("Grey ramps")},
      {QStringLiteral("sharpness"), QT_TR_NOOP("Sharpness and text")},
      {QStringLiteral("grid"), QT_TR_NOOP("Grid and circles")},
      {QStringLiteral("edges"), QT_TR_NOOP("Edges")},
      {QStringLiteral("bars"), QT_TR_NOOP("Colour bars")},
      {QStringLiteral("color-ramps"), QT_TR_NOOP("Colour ramps")},
      {QStringLiteral("white"), QT_TR_NOOP("White")},
      {QStringLiteral("black"), QT_TR_NOOP("Black")},
      {QStringLiteral("red"), QT_TR_NOOP("Red")},
      {QStringLiteral("green"), QT_TR_NOOP("Green")},
      {QStringLiteral("blue"), QT_TR_NOOP("Blue")},
      {QStringLiteral("cyan"), QT_TR_NOOP("Cyan")},
      {QStringLiteral("magenta"), QT_TR_NOOP("Magenta")},
      {QStringLiteral("yellow"), QT_TR_NOOP("Yellow")},
      {QStringLiteral("gray"), QT_TR_NOOP("Grey 50 %")},
      {QStringLiteral("motion"), QT_TR_NOOP("Moving blocks")},
  };
  const auto it = names.constFind(id);
  return it == names.constEnd() ? id : tr(it.value());
}

QString MonitorTestPage::patternHint(const QString& id) {
  if (id == QLatin1String("black-level"))
    return tr(
        "Every square should stand out from the black, at least from 2 or 3 on. If the first ones vanish, "
        "raise the brightness; if the black looks grey, lower it.");
  if (id == QLatin1String("white-level"))
    return tr("Every square should stand out from the white. If the last ones melt into it, lower the contrast.");
  if (id == QLatin1String("gamma"))
    return tr(
        "Step back or squint: the number over the column whose patch blends into its stripes is the display's gamma; "
        "2.2 is the usual target.");
  if (id == QLatin1String("gray-ramp"))
    return tr(
        "The top ramp should be smooth and the bands below evenly spaced, all neutral grey with no colour "
        "tint.");
  if (id == QLatin1String("sharpness"))
    return tr(
        "Fine lines and checks should look even and crisp, without halos or moiré, and small text clean: "
        "use the native resolution and a neutral sharpness setting.");
  if (id == QLatin1String("grid"))
    return tr(
        "Lines straight and evenly spaced and circles round: anything else means scaling or a wrong aspect "
        "ratio.");
  if (id == QLatin1String("edges"))
    return tr(
        "The outer white line should show on all four sides. If it does not, the picture is cropped "
        "(overscan): the yellow marks are 10 pixels apart.");
  if (id == QLatin1String("bars") || id == QLatin1String("color-ramps"))
    return tr("Colours clean and distinct, ramps smooth from dark to full without bands or jumps.");
  if (id == QLatin1String("black"))
    return tr(
        "Look for pixels that stay lit, and in a dark room for light leaking at the edges or corners "
        "(backlight bleed).");
  if (id == QLatin1String("motion"))
    return tr("The blocks should move smoothly at every speed, with sharp edges and no trail behind them.");
  return tr(
      "Look for pixels that stay dark or lit (dead or stuck pixels), and for patches of uneven brightness "
      "or tint.");
}

void MonitorTestPage::fillScreens() {
  const QString wanted = QSettings().value(QStringLiteral("monitortest/screen")).toString();
  const QSignalBlocker block(screenBox_);
  screenBox_->clear();
  for (QScreen* s : QGuiApplication::screens()) {
    const QSize px = s->size() * s->devicePixelRatio();
    QString text = s->name();
    const QString model = (s->manufacturer() + QLatin1Char(' ') + s->model()).trimmed();
    if (!model.isEmpty() && model != text) text = model + QStringLiteral(" (") + text + QLatin1Char(')');
    if (text.isEmpty()) text = tr("Screen %1").arg(screenBox_->count() + 1);
    text += QStringLiteral(" — %1 × %2, %3 Hz").arg(px.width()).arg(px.height()).arg(fmt::number(s->refreshRate(), 0));
    screenBox_->addItem(text, s->name());
    if (s->name() == wanted || (wanted.isEmpty() && s == QGuiApplication::primaryScreen()))
      screenBox_->setCurrentIndex(screenBox_->count() - 1);
  }
  start_->setEnabled(screenBox_->count() > 0);
  updateDetails();
}

QScreen* MonitorTestPage::screen() const {
  const QString name = screenBox_->currentData().toString();
  for (QScreen* s : QGuiApplication::screens()) {
    if (s->name() == name) return s;
  }
  return QGuiApplication::primaryScreen();
}

void MonitorTestPage::updateDetails() {
  QScreen* s = screen();
  if (!s || !expert_) {
    details_->setVisible(false);
    return;
  }
  const QSizeF mm = s->physicalSize();
  const QSize px = s->size() * s->devicePixelRatio();
  QStringList parts;
  parts << tr("Scale %1 %").arg(fmt::number(s->devicePixelRatio() * 100, 0));
  if (mm.width() > 0 && mm.height() > 0) {
    const double inches = std::hypot(mm.width(), mm.height()) / 25.4;
    parts
        << tr("%1 × %2 mm, %3\"").arg(fmt::number(mm.width(), 0), fmt::number(mm.height(), 0), fmt::number(inches, 1));
    parts << tr("%1 pixels per inch").arg(fmt::number(px.width() / (mm.width() / 25.4), 0));
  }
  parts << tr("%n bit(s) per pixel", nullptr, s->depth());
  details_->setText(parts.join(QStringLiteral(" · ")));
  details_->setVisible(true);
}

void MonitorTestPage::setExpert(bool expert) {
  expert_ = expert;
  updateDetails();
}

void MonitorTestPage::start(int pattern) {
  if (window_) window_->close();
  window_ = new PatternWindow(screen(), pattern);
  window_->showFullScreen();
  window_->activateWindow();
}

PatternWindow* MonitorTestPage::open(const QString& id) {
  const int index = lhw::patternIndex(id.toStdString());
  if (index < 0) return nullptr;
  start(index);
  return window_;
}
