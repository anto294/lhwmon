#include "Icons.h"

#include <QHash>
#include <QIconEngine>
#include <QLabel>
#include <QLinearGradient>
#include <QPainter>
#include <QPixmapCache>
#include <QSvgRenderer>

#include "Theme.h"

namespace icons {

namespace {

// Path data only; the <svg> wrapper and stroke attributes are added below.
const QHash<QString, QString>& shapes() {
  static const QHash<QString, QString> s = {
      {"summary",
       R"(<rect x="3" y="3" width="7.5" height="9" rx="2"/><rect x="13.5" y="3" width="7.5" height="5" rx="2"/>
                     <rect x="13.5" y="11" width="7.5" height="10" rx="2"/><rect x="3" y="15" width="7.5" height="6" rx="2"/>)"},
      {"sensors", R"(<path d="M3 12h4l2.5-6 5 12 2.5-6h4"/>)"},
      {"chart", R"(<path d="M4 4v16h16"/><path d="m7 15 4-5 3 3 5-6"/>)"},
      {"record", R"(<path d="M6 3h9l4 4v14H6z"/><path d="M14 3v5h5"/><path d="M9 12h7M9 15.5h7M9 19h4"/>)"},
      {"bell", R"(<path d="M6 16V11a6 6 0 0 1 12 0v5l1.5 2h-15z"/><path d="M10 20.5a2 2 0 0 0 4 0"/>)"},
      {"info", R"(<circle cx="12" cy="12" r="9"/><path d="M12 11v6M12 7.5v.5"/>)"},
      {"star", R"(<path d="m12 3.5 2.6 5.3 5.9.9-4.3 4.1 1 5.8-5.2-2.7-5.2 2.7 1-5.8-4.3-4.1 5.9-.9z"/>)"},
      {"heart",
       R"(<path d="M12 20s-7.5-4.6-7.5-10.2A4.3 4.3 0 0 1 12 7.4a4.3 4.3 0 0 1 7.5 2.4C19.5 15.4 12 20 12 20z"/>)"},
      {"link",
       R"(<path d="M10 14a4 4 0 0 0 5.7 0l3-3a4 4 0 0 0-5.7-5.7l-1 1"/><path d="M14 10a4 4 0 0 0-5.7 0l-3 3a4 4 0 0 0 5.7 5.7l1-1"/>)"},
      {"tray", R"(<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M3 16h18M14.5 18h3"/>)"},
      {"save",
       R"(<path d="M12 3.5v11M7.5 10l4.5 4.5 4.5-4.5"/><path d="M4 15v3.5a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V15"/>)"},
      {"panel",
       R"(<rect x="3" y="3" width="18" height="18" rx="2"/><rect x="12" y="6" width="6" height="7" rx="1.5"/>)"},
      {"check", R"(<path d="m5 12.5 4.5 4.5L19 7.5"/>)"},
      {"warning", R"(<path d="M12 4 2.8 19.5h18.4z"/><path d="M12 10v4.5M12 17v.4"/>)"},
      {"podium",
       R"(<path d="M9 20.5V5.5a1 1 0 0 1 1-1h4a1 1 0 0 1 1 1v15"/><path d="M9 10.5H4a1 1 0 0 0-1 1v8a1 1 0 0 0 1 1h16a1 1 0 0 0 1-1v-5a1 1 0 0 0-1-1h-5"/>)"},
      {"diagnose",
       R"(<path d="M5 3.5H4v5a4.5 4.5 0 0 0 9 0v-5h-1"/><path d="M8.5 13v2.5a5 5 0 0 0 10 0V13"/><circle cx="18.5" cy="10.5" r="2.5"/>)"},
      {"report",
       R"(<path d="M14 3H7a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2V8z"/><path d="M14 3v5h5M9 12.5h6M9 16h6"/>)"},
      {"pulse", R"(<path d="M3 12h4l2.5-6 5 12 2.5-6h4"/>)"},
      {"cpu", R"(<rect x="6" y="6" width="12" height="12" rx="2"/><rect x="9.5" y="9.5" width="5" height="5" rx="1"/>
                 <path d="M9 2.5v3M15 2.5v3M9 18.5v3M15 18.5v3M2.5 9h3M2.5 15h3M18.5 9h3M18.5 15h3"/>)"},
      {"memory",
       R"(<rect x="2.5" y="7" width="19" height="9" rx="1.5"/><path d="M6.5 10v3M10 10v3M14 10v3M17.5 10v3M5 16v3M19 16v3"/>)"},
      {"board", R"(<rect x="3" y="3" width="18" height="18" rx="2.5"/><rect x="7" y="7" width="5" height="5" rx="1"/>
                   <path d="M15 7h2.5M15 10h2.5M7 15.5h10M7 18h6"/>)"},
      {"gpu",
       R"(<rect x="2.5" y="6" width="19" height="11" rx="2"/><circle cx="9" cy="11.5" r="3"/><path d="M15 9.5h3.5M15 13.5h3.5M5 17v2.5M8 17v2.5"/>)"},
      {"disk",
       R"(<rect x="3" y="4" width="18" height="16" rx="2.5"/><circle cx="12" cy="11" r="4"/><circle cx="12" cy="11" r="0.8"/><path d="M6.5 17h2"/>)"},
      {"display", R"(<rect x="3" y="4" width="18" height="12" rx="2"/><path d="M8 20h8M12 16v4"/>)"},
      {"network",
       R"(<rect x="9" y="2.5" width="6" height="5" rx="1"/><rect x="2.5" y="16.5" width="6" height="5" rx="1"/>
                     <rect x="15.5" y="16.5" width="6" height="5" rx="1"/><path d="M12 7.5v4.5M5.5 16.5V12h13v4.5"/>)"},
      {"wifi",
       R"(<path d="M2.5 9a14 14 0 0 1 19 0"/><path d="M5.5 12.5a9.5 9.5 0 0 1 13 0"/><path d="M8.5 16a5 5 0 0 1 7 0"/>
                   <circle cx="12" cy="19.3" r="0.9"/>)"},
      {"globe", R"(<circle cx="12" cy="12" r="9"/><path d="M3 12h18M12 3a14 14 0 0 1 0 18M12 3a14 14 0 0 0 0 18"/>)"},
      {"os",
       R"(<rect x="2.5" y="4" width="19" height="13" rx="2"/><path d="M8 21h8M12 17v4M6.5 8.5l3 2.5-3 2.5M11.5 13.5h4"/>)"},
      {"thermometer", R"(<path d="M14 14.8V5a2 2 0 0 0-4 0v9.8a4 4 0 1 0 4 0z"/><path d="M12 11v6"/>)"},
      {"fan",
       R"(<circle cx="12" cy="12" r="1.6"/><path d="M12 10.4c-1-3.4.3-6.9 3-6.9 2.3 0 2.6 3.6-1.4 6.3M13.6 12c3.4-1 6.9.3 6.9 3 0 2.3-3.6 2.6-6.3-1.4
                 M12 13.6c1 3.4-.3 6.9-3 6.9-2.3 0-2.6-3.6 1.4-6.3M10.4 12c-3.4 1-6.9-.3-6.9-3 0-2.3 3.6-2.6 6.3 1.4"/>)"},
      {"flame",
       R"(<path d="M12 21c-3.6 0-6-2.4-6-5.6 0-3.4 2.6-5.2 3.4-8.4 1.6 1.3 2.4 2.8 2.4 4.4 1-.6 1.7-1.8 1.9-3.2 2.2 1.8 4.3 4.3 4.3 7.2 0 3.2-2.4 5.6-6 5.6z"/>)"},
      {"stopwatch", R"(<circle cx="12" cy="13.5" r="7.5"/><path d="M12 13.5V9.5M9.5 2.5h5M12 2.5V6M18 6.5l1.6-1.6"/>)"},
      {"bolt", R"(<path d="M13 2.5 4.5 13.5H12l-1 8 8.5-11H12z"/>)"},
      {"power", R"(<path d="M12 3v8"/><path d="M6.3 7.2a8 8 0 1 0 11.4 0"/>)"},
      {"settings",
       R"(<circle cx="12" cy="12" r="3"/><path d="M12 2.5v3M12 18.5v3M2.5 12h3M18.5 12h3M5.3 5.3l2.1 2.1M16.6 16.6l2.1 2.1
                   M5.3 18.7l2.1-2.1M16.6 7.4l2.1-2.1"/><circle cx="12" cy="12" r="6.5"/>)"},
      {"chevron-down", R"(<path d="m7 10 5 5 5-5"/>)"},
      {"chevron-right", R"(<path d="m10 7 5 5-5 5"/>)"},
      {"reset", R"(<path d="M4 12a8 8 0 1 0 2.4-5.7"/><path d="M4 3.5v4.5h4.5"/>)"},
      {"search", R"(<circle cx="10.5" cy="10.5" r="6.5"/><path d="m20.5 20.5-5.2-5.2"/>)"},
      {"clock", R"(<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3.5 2"/>)"},
      {"gauge", R"(<path d="M4.5 18a9 9 0 1 1 15 0"/><path d="m12 13 4-5"/><circle cx="12" cy="13.5" r="1.3"/>)"},
      {"shield",
       R"(<path d="M12 3 4.5 6v5.5c0 4.6 3.2 8.4 7.5 9.5 4.3-1.1 7.5-4.9 7.5-9.5V6z"/><path d="m9 12 2 2 4-4"/>)"},
      {"layers", R"(<path d="m12 3 9 5-9 5-9-5z"/><path d="m3 13 9 5 9-5"/>)"},
      {"lock", R"(<rect x="4.5" y="10.5" width="15" height="10.5" rx="2.5"/><path d="M8 10.5V7.5a4 4 0 0 1 8 0v3"/>)"},
      {"unlock",
       R"(<rect x="4.5" y="10.5" width="15" height="10.5" rx="2.5"/><path d="M8 10.5V7.5a4 4 0 0 1 7.7-1.5"/>)"},
      {"chip", R"(<rect x="5" y="5" width="14" height="14" rx="2"/><path d="M9 9h6v6H9z"/>)"},
      {"usb",
       R"(<path d="M12 21V4M12 4l-2 2.5M12 4l2 2.5M12 16l-4.5-3V10M12 14l4.5-2.5V9"/><circle cx="12" cy="19.5" r="1.5"/>
                 <circle cx="7.5" cy="9" r="1.2"/><rect x="15.3" y="6.8" width="2.4" height="2.4" rx="0.4"/>)"},
      {"audio",
       R"(<path d="M4 9.5h3.5L12 5.5v13l-4.5-4H4z"/><path d="M15.5 9a4 4 0 0 1 0 6M18 6.5a7.5 7.5 0 0 1 0 11"/>)"},
      {"battery",
       R"(<rect x="3" y="7" width="16" height="10" rx="2.5"/><path d="M21.5 10.5v3"/><path d="M6.5 10.5v3M9.5 10.5v3"/>)"},
      {"sun",
       R"(<circle cx="12" cy="12" r="4"/><path d="M12 2.5v2M12 19.5v2M2.5 12h2M19.5 12h2M5.3 5.3l1.4 1.4M17.3 17.3l1.4 1.4M5.3 18.7l1.4-1.4M17.3 6.7l1.4-1.4"/>)"},
      {"moon", R"(<path d="M20 14.5A8 8 0 0 1 9.5 4a8 8 0 1 0 10.5 10.5z"/>)"},
      {"contrast", R"(<circle cx="12" cy="12" r="8.5"/><path d="M12 3.5a8.5 8.5 0 0 1 0 17z" fill="currentColor"/>)"},
      {"plug",
       R"(<path d="M9 3v4.5M15 3v4.5"/><path d="M6.5 7.5h11v3.5a5.5 5.5 0 0 1-11 0z"/><path d="M12 16.5V21"/>)"},
  };
  return s;
}

}  // namespace

QPixmap pixmap(const QString& name, const QColor& color, int size, qreal dpr) {
  const QString body = shapes().value(name, shapes().value("chip"));
  const QString svg =
      QStringLiteral(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="%1" )"
                     R"(stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">%2</svg>)")
          .arg(color.name(), QString(body).replace(QStringLiteral("currentColor"), color.name()));
  QSvgRenderer renderer(svg.toUtf8());
  const int px = qRound(size * dpr);
  QPixmap pm(px, px);
  pm.fill(Qt::transparent);
  QPainter p(&pm);
  p.setRenderHint(QPainter::Antialiasing);
  renderer.render(&p);
  // The hues of quantities fade into their next; what says how things stand,
  // and the greys, stay plain.
  if (const auto role = lhw::roleOf(
          {static_cast<uint8_t>(color.red()), static_cast<uint8_t>(color.green()), static_cast<uint8_t>(color.blue())});
      role && *role >= lhw::ColorRole::Accent && *role < lhw::ColorRole::Ok) {
    QLinearGradient hue(0, 0, px, px);
    hue.setStops(theme::duotone(color));
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(pm.rect(), hue);
  }
  p.end();
  pm.setDevicePixelRatio(dpr);
  return pm;
}

namespace {

// Draws the icon when asked, in the colours of the scheme in use then.
class TintedEngine : public QIconEngine {
 public:
  TintedEngine(QString name, QColor normal, QColor selected)
      : name_(std::move(name)), normal_(normal), selected_(selected) {}

  void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State state) override {
    const qreal dpr = painter->device() != nullptr ? painter->device()->devicePixelRatioF() : 1.0;
    const int side = qMin(rect.width(), rect.height());
    const QPixmap pm = render(side, dpr, mode, state);
    painter->drawPixmap(QRect(rect.x() + (rect.width() - side) / 2, rect.y() + (rect.height() - side) / 2, side, side),
                        pm);
  }
  QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override {
    return render(qMin(size.width(), size.height()), 1.0, mode, state);
  }
  QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state, qreal scale) override {
    return render(qMin(size.width(), size.height()), scale, mode, state);
  }
  QSize actualSize(const QSize& size, QIcon::Mode, QIcon::State) override {
    const int side = qMin(size.width(), size.height());
    return {side, side};
  }
  QIconEngine* clone() const override { return new TintedEngine(name_, normal_, selected_); }
  QString key() const override { return QStringLiteral("lhwmon-tinted"); }

 private:
  QPixmap render(int side, qreal dpr, QIcon::Mode mode, QIcon::State state) const {
    QColor color =
        theme::live(mode == QIcon::Selected || mode == QIcon::Active || state == QIcon::On ? selected_ : normal_);
    if (mode == QIcon::Disabled) color = theme::live(theme::colors().faint);
    const QString key =
        QStringLiteral("lhwicon:%1:%2:%3:%4").arg(name_).arg(color.name(QColor::HexArgb)).arg(side).arg(dpr);
    QPixmap pm;
    if (QPixmapCache::find(key, &pm)) return pm;
    pm = icons::pixmap(name_, color, qMax(1, side), dpr);
    QPixmapCache::insert(key, pm);
    return pm;
  }

  QString name_;
  QColor normal_, selected_;
};

}  // namespace

QIcon icon(const QString& name, const QColor& normal, const QColor& selected) {
  return QIcon(new TintedEngine(name, normal, selected));
}

QIcon icon(const QString& name, const QColor& color) { return icon(name, color, color); }

void setLabelIcon(QLabel* label, const QString& name, const QColor& color, int size) {
  label->setProperty("lhwIconName", name);
  label->setProperty("lhwIconColor", color);
  label->setProperty("lhwIconSize", size);
  label->setPixmap(pixmap(name, theme::live(color), size, label->devicePixelRatioF()));
}

void refreshLabelIcon(QLabel* label) {
  const QVariant name = label->property("lhwIconName");
  if (!name.isValid()) return;
  label->setPixmap(pixmap(name.toString(), theme::live(label->property("lhwIconColor").value<QColor>()),
                          label->property("lhwIconSize").toInt(), label->devicePixelRatioF()));
}

}  // namespace icons
