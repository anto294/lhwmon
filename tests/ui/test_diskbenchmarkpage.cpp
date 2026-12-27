#include <QComboBox>
#include <QPushButton>
#include <QSettings>
#include <QTreeWidget>

#include "DiskBenchmarkPage.h"
#include "SystemProfile.h"
#include "UiTestSupport.h"

namespace {

lhw::Drive drive(const char* name, const char* model, const char* serial) {
  lhw::Drive d;
  d.name = name;
  d.model = model;
  d.serial = serial;
  d.size = 32000000000;
  d.transport = "USB";
  return d;
}

}  // namespace

// Drives come and go while the page is open. The one the user chose is never
// taken for another, not even for one that gets its name.
TEST(diskbench_keeps_the_chosen_drive) {
  const lhw::Drive disk = drive("sda", "Samsung SSD 860", "S3Z1");
  const lhw::Drive stick = drive("sdb", "Ultra", "4C530001");
  const lhw::Drive twin = drive("sdb", "Ultra", "4C530002");
  SystemProfile profile;
  profile.drives = {disk};
  DiskBenchmarkPage page(profile, nullptr);
  auto* box = page.findChild<QComboBox*>(QStringLiteral("Drives"));
  CHECK_EQ(box->count(), 1);

  // A new one is offered, not chosen.
  profile.drives = {disk, stick};
  page.drivesChanged();
  CHECK_EQ(box->count(), 2);
  CHECK(box->currentText().contains(QStringLiteral("Samsung")));

  box->setCurrentIndex(1);
  CHECK_EQ(QSettings().value(QStringLiteral("diskbench/drive")).toString().toStdString(), std::string("sdb"));
  // One like it takes its place, and its name.
  profile.drives = {disk, twin};
  page.drivesChanged();
  CHECK_EQ(box->count(), 3);
  CHECK(box->currentText().endsWith(QStringLiteral(", unplugged")));
  profile.drives = {disk};
  page.drivesChanged();
  page.drivesChanged();
  CHECK_EQ(box->count(), 2);
  CHECK(box->currentText().endsWith(QStringLiteral("(sdb), unplugged")));
  // Back again.
  profile.drives = {stick, disk};
  page.drivesChanged();
  CHECK_EQ(box->count(), 2);
  CHECK(box->currentText().endsWith(QStringLiteral("(sdb)")));
  // Another one chosen: nothing is left of the first when it goes.
  box->setCurrentIndex(1);
  profile.drives = {disk};
  page.drivesChanged();
  CHECK_EQ(box->count(), 1);
  CHECK(box->currentText().contains(QStringLiteral("Samsung")));
}

TEST(diskbench_begins_with_the_first_drive_that_comes) {
  SystemProfile profile;
  DiskBenchmarkPage page(profile, nullptr);
  auto* box = page.findChild<QComboBox*>(QStringLiteral("Drives"));
  CHECK_EQ(box->count(), 0);
  const auto why = [&page] { return page.findChild<QTreeWidget*>()->topLevelItem(0)->text(0).toStdString(); };
  CHECK_EQ(why(), std::string("No drives found."));
  profile.drives = {drive("sdb", "Ultra", "4C530001")};
  page.drivesChanged();
  CHECK_EQ(box->count(), 1);
  CHECK_EQ(box->currentIndex(), 0);
  CHECK_EQ(why(), std::string("No results of this drive yet: press Run."));
}
