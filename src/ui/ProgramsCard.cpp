#include "ProgramsCard.h"

#include <QGridLayout>
#include <QLabel>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "Format.h"
#include "Sampler.h"
#include "Theme.h"

ProgramsCard::ProgramsCard(Of of, QWidget* parent)
    : SectionCard(QStringLiteral("layers"),
                  of == Of::Processor ? tr("Programs that use it most") : tr("Programs that take the most"), parent),
      of_(of) {
  const auto& c = theme::colors();
  setNote((of == Of::Processor ? tr("share of the whole processor") : tr("memory of their own")).toHtmlEscaped());
  if (lhw::SysFs::inFlatpak()) {
    auto* why = new QLabel(tr("The Flatpak version cannot see the other programs: the sandbox hides them."));
    why->setWordWrap(true);
    why->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));
    body()->addWidget(why);
    return;
  }

  auto* grid = new QGridLayout;
  grid->setHorizontalSpacing(16);
  grid->setVerticalSpacing(8);
  // The names have a third of the line, whatever they are: the bars begin at
  // the same place, and stay there.
  grid->setColumnStretch(0, 1);
  grid->setColumnStretch(1, 2);
  for (int i = 0; i < kRows; i++) {
    Row r{new ElidedLabel, new Meter, new QLabel};
    r.name->setMinimumWidth(90);
    r.name->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
    r.value->setFont(figures(r.value->font(), 1));
    r.value->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
    r.value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    r.value->setMinimumWidth(fontMetrics().horizontalAdvance(QStringLiteral("000.0 MiB")) + 12);
    grid->addWidget(r.name, i, 0);
    grid->addWidget(r.share, i, 1, Qt::AlignVCenter);
    grid->addWidget(r.value, i, 2);
    r.share->hide();
    rows_ << r;
  }
  body()->addLayout(grid);
  // As high from the start as it will be: the page does not move under who reads it.
  rows_.front().name->setText(tr("Looking…"));
}

void ProgramsCard::showEvent(QShowEvent* e) {
  SectionCard::showEvent(e);
  emit looked(true);
}

void ProgramsCard::hideEvent(QHideEvent* e) {
  SectionCard::hideEvent(e);
  emit looked(false);
}

void ProgramsCard::onSnapshot(const Snapshot& s) {
  if (!s.programs || rows_.isEmpty()) return;
  const bool memory = of_ == Of::Memory;
  const auto weight = [memory](const lhw::Program& p) { return memory ? static_cast<double>(p.memory) : p.cpu; };
  std::vector<lhw::Program> most;
  for (const lhw::Program& p : s.programs->programs)
    if (weight(p) > 0) most.push_back(p);  // not the ones that are not known yet, either
  if (most.empty()) return;
  std::sort(most.begin(), most.end(), [&weight](const lhw::Program& a, const lhw::Program& b) {
    return weight(a) != weight(b) ? weight(a) > weight(b) : a.name < b.name;
  });
  const double all = memory ? (s.mem ? static_cast<double>(s.mem->total) : 0) : 100;
  for (int i = 0; i < kRows; i++) {
    const Row& r = rows_[i];
    const bool there = i < static_cast<int>(most.size());
    // Their place is kept: the page does not move when there are fewer.
    r.share->setVisible(there);
    if (!there) {
      r.name->setText({});
      r.value->setText({});
      r.name->setToolTip({});
      continue;
    }
    const lhw::Program& p = most[static_cast<size_t>(i)];
    r.name->setText(p.kernel ? tr("Linux kernel") : QString::fromStdString(p.name));
    r.name->setToolTip(tr("%n process(es)", nullptr, p.processes));
    const double share = all > 0 ? weight(p) / all : 0;
    if (memory)
      r.share->setValue(share, theme::colors().violet);
    else
      r.share->setLoad(share);
    r.value->setText(memory ? fmt::bytes(p.memory) : QStringLiteral("%1 %").arg(fmt::number(p.cpu, 1)));
  }
  setNote((s.programs->all ? (memory ? tr("memory of their own") : tr("share of the whole processor"))
                           : tr("only your own: this system hides the others"))
              .toHtmlEscaped());
}
