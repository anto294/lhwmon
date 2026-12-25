#include "ChannelPicker.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSet>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>

#include "Channels.h"
#include "Icons.h"
#include "Theme.h"

ChannelPicker::ChannelPicker(ChannelCatalog* catalog, QWidget* parent) : QWidget(parent), catalog_(catalog) {
  const auto& c = theme::colors();
  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(0, 0, 0, 0);
  filter_ = new QLineEdit;
  filter_->setPlaceholderText(tr("Filter…"));
  filter_->setClearButtonEnabled(true);
  filter_->addAction(icons::icon("search", c.faint), QLineEdit::LeadingPosition);
  v->addWidget(filter_);
  list_ = new QTreeWidget;
  list_->setHeaderHidden(true);
  list_->setRootIsDecorated(false);
  list_->setIndentation(14);
  list_->setIconSize(QSize(15, 15));
  list_->setSelectionMode(QAbstractItemView::NoSelection);
  list_->setMinimumHeight(320);
  v->addWidget(list_, 1);
  auto* countRow = new QHBoxLayout;
  count_ = new QLabel;
  count_->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));
  countRow->addWidget(count_, 1);
  clear_ = new QPushButton(tr("Clear"));
  clear_->setToolTip(tr("Untick every sensor"));
  countRow->addWidget(clear_);
  v->addLayout(countRow);

  connect(clear_, &QPushButton::clicked, this, [this] {
    setChosenFromSet({});
    fill();
    emit chosenChanged(chosen_);
  });
  connect(filter_, &QLineEdit::textChanged, this, &ChannelPicker::fill);
  connect(list_, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item) {
    const QString id = item->data(0, Qt::UserRole).toString();
    if (filling_ || id.isEmpty()) return;
    QSet<QString> set(chosen_.begin(), chosen_.end());
    if (item->checkState(0) == Qt::Checked)
      set.insert(id);
    else
      set.remove(id);
    setChosenFromSet(set);
    updateCount();
    emit chosenChanged(chosen_);
  });
  connect(catalog_, &ChannelCatalog::appeared, this, &ChannelPicker::fill);
  connect(catalog_, &ChannelCatalog::grew, this, &ChannelPicker::fill);
  connect(catalog_, &ChannelCatalog::namesChanged, this, &ChannelPicker::fill);
  fill();
}

void ChannelPicker::setChosen(const QStringList& ids) {
  setChosenFromSet(QSet<QString>(ids.begin(), ids.end()));
  fill();
}

void ChannelPicker::setChosenFromSet(const QSet<QString>& ids) {
  chosen_.clear();
  QSet<QString> missing = ids;
  for (const auto& ch : catalog_->channels()) {
    if (missing.remove(ch.id)) chosen_ << ch.id;
  }
  // Of a device that is not plugged in: still chosen for when it is.
  QStringList later(missing.begin(), missing.end());
  later.sort();
  chosen_ << later;
}

void ChannelPicker::setListMinimumHeight(int height) { list_->setMinimumHeight(height); }

void ChannelPicker::fill() {
  const auto& c = theme::colors();
  const QString text = filter_->text().trimmed();
  const QSet<QString> chosen(chosen_.begin(), chosen_.end());
  const int scroll = list_->verticalScrollBar() ? list_->verticalScrollBar()->value() : 0;
  filling_ = true;
  list_->clear();
  QTreeWidgetItem* group = nullptr;
  QString groupName;
  for (const auto& ch : catalog_->channels()) {
    const bool on = chosen.contains(ch.id);
    if (!on && !ch.offered()) continue;
    if (!text.isEmpty() && !ch.name.contains(text, Qt::CaseInsensitive) &&
        !ch.group.contains(text, Qt::CaseInsensitive))
      continue;
    if (!group || ch.group != groupName) {
      group = new QTreeWidgetItem(list_, {ch.group});
      group->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable | Qt::ItemIsAutoTristate);
      QFont f = list_->font();
      f.setBold(true);
      group->setFont(0, f);
      group->setForeground(0, c.text);
      groupName = ch.group;
    }
    auto* item = new QTreeWidgetItem(group, {ch.name});
    item->setData(0, Qt::UserRole, ch.id);
    item->setIcon(0, icons::icon(ch.icon, c.muted));
    item->setForeground(0, c.muted);
    item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
    item->setCheckState(0, on ? Qt::Checked : Qt::Unchecked);
    item->setToolTip(0, ch.seen && !ch.gone ? QStringLiteral("%1 · %2").arg(ch.group, ch.name)
                                            : tr("%1 · %2\nNo reading at the moment").arg(ch.group, ch.name));
  }
  if (list_->topLevelItemCount() == 0) {
    auto* empty = new QTreeWidgetItem(list_, {text.isEmpty() ? tr("No readings yet") : tr("Nothing matches")});
    empty->setFlags(Qt::NoItemFlags);
    empty->setForeground(0, c.faint);
  }
  list_->expandAll();
  if (list_->verticalScrollBar()) list_->verticalScrollBar()->setValue(scroll);
  filling_ = false;
  updateCount();
}

void ChannelPicker::updateCount() {
  // The ones on the list.
  const auto n =
      std::count_if(chosen_.begin(), chosen_.end(), [this](const QString& id) { return catalog_->indexOf(id) >= 0; });
  count_->setText(n == 0 ? tr("Nothing chosen yet") : n == 1 ? tr("1 sensor chosen") : tr("%1 sensors chosen").arg(n));
  clear_->setEnabled(!chosen_.isEmpty());
}
