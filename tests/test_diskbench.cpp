#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "DiskBench.h"
#include "Privileged.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

// A file of `mib` MiB of the write pattern, as a stand-in drive.
std::string makeDrive(const test::FakeRoot& r, const std::string& p, int mib) {
  std::string bytes(static_cast<size_t>(mib) << 20U, '\0');
  diskPattern(0, reinterpret_cast<uint8_t*>(bytes.data()), bytes.size());
  r.put(p, bytes, false);
  return r.root() + p;
}

}  // namespace

TEST(diskbench_specs) {
  const auto& tests = diskTests();
  CHECK_EQ(tests.size(), size_t(9));
  std::set<std::string> ids;
  bool writes = false;
  for (const auto& t : tests) {
    CHECK(ids.insert(t.id).second);
    CHECK(diskSpec(t.id) == &t);
    CHECK(!writes || t.write);  // reads come first
    writes = writes || t.write;
    if (t.write) CHECK(t.block % kDiskPage == 0 && t.block > 0);
    CHECK(t.depth >= 1);
  }
  CHECK(diskSpec("read.access") && diskSpec("read.access")->block == 0);
  CHECK(diskSpec("nope") == nullptr);
}

TEST(diskbench_sample_format) {
  DiskSample s;
  s.ops = 1234;
  s.bytes = 1234 * 4096;
  s.seconds = 0.5;
  s.latencySum = 0.25;
  s.latencyMax = 0.003;
  s.next = 8 << 20;
  const auto back = parseDiskSample(formatDiskSample(s));
  CHECK(back.has_value());
  CHECK_EQ(back->ops, s.ops);
  CHECK_EQ(back->bytes, s.bytes);
  CHECK_NEAR(back->seconds, 0.5, 1e-6);
  CHECK_NEAR(back->latencySum, 0.25, 1e-6);
  CHECK_NEAR(back->latencyMax, 0.003, 1e-6);
  CHECK_EQ(back->next, s.next);
  CHECK_NEAR(back->megabytesPerSecond(), 1234 * 4096 / 0.5 / 1e6, 1e-6);
  CHECK_NEAR(back->iops(), 2468, 1e-6);
  CHECK_NEAR(back->latency(), 0.25 / 1234, 1e-9);
  for (const char* bad : {"", "1 2 3 4 5", "1 2 3 4 5 6 7", "1 2 x 4 5 6", "-1 2 3 4 5 6", "1 2 3 4 5 6x"})
    CHECK(!parseDiskSample(bad).has_value());

  DiskSample a = *back;
  DiskSample b = *back;
  b.latencyMax = 0.01;
  b.next = 3;
  a.add(b);
  CHECK_EQ(a.ops, uint64_t(2468));
  CHECK_NEAR(a.latencyMax, 0.01, 1e-12);
  CHECK_EQ(a.next, uint64_t(3));
  b.ok = false;
  b.error = "boom";
  a.add(b);
  CHECK(!a.ok);
  CHECK_EQ(a.error, std::string("boom"));
}

TEST(diskbench_pattern) {
  std::vector<uint8_t> a(3 * kDiskPage), b(kDiskPage);
  diskPattern(1 << 20, a.data(), a.size());
  CHECK(diskPatternMatches(1 << 20, a.data(), a.size()));
  // Any page can be made on its own and matches the long run.
  diskPattern((1 << 20) + kDiskPage, b.data(), b.size());
  CHECK(std::memcmp(a.data() + kDiskPage, b.data(), kDiskPage) == 0);
  CHECK(!diskPatternMatches(0, a.data(), a.size()));  // right bytes, wrong place
  // Pages a MiB apart share their bytes but not their stamps.
  std::vector<uint8_t> c(kDiskPage);
  diskPattern(2 << 20, c.data(), c.size());
  CHECK(std::memcmp(a.data() + 16, c.data() + 16, kDiskPage - 16) == 0);
  CHECK(std::memcmp(a.data(), c.data(), 16) != 0);
  a[2 * kDiskPage + 100] ^= 1;
  CHECK(!diskPatternMatches(1 << 20, a.data(), a.size()));
  std::vector<uint8_t> zero(kDiskPage, 0);
  CHECK(!diskPatternMatches(0, zero.data(), zero.size()));
}

TEST(diskbench_names_and_space) {
  for (const char* good : {"nvme0n1", "nvme12n3", "sda", "sdab", "mmcblk0", "vda", "xvdb"})
    CHECK(priv::validBlockDiskName(good));
  for (const char* bad : {"nvme0", "nvme0n1p1", "nvmen1", "sda1", "sd", "mmcblk0p1", "mmcblk", "dm-0", "md0", "loop0",
                          "../sda", "sda/..", "zram0", "nvme0n", "vd", "sdabcd"})
    CHECK(!priv::validBlockDiskName(bad));

  FsUsage u;
  u.total = uint64_t{100} << 30;
  u.available = uint64_t{50} << 30;
  CHECK_EQ(diskScratchSize(u, uint64_t{1} << 30), uint64_t{1} << 30);
  u.available = uint64_t{6} << 30;  // margin is 5 GiB here
  CHECK_EQ(diskScratchSize(u, uint64_t{4} << 30), uint64_t{1} << 30);
  u.available = uint64_t{5} << 30;
  CHECK_EQ(diskScratchSize(u, uint64_t{1} << 30), uint64_t(0));
  u.total = uint64_t{8} << 30;  // margin 1 GiB
  u.available = (uint64_t{1} << 30) + (uint64_t{32} << 20);
  CHECK_EQ(diskScratchSize(u, uint64_t{1} << 30), uint64_t(0));  // under 64 MiB left: no
}

// Where a folder really is decides which drive the write tests write to.
TEST(diskbench_folder_really_on_the_drive) {
  test::FakeRoot r;
  std::vector<MountedFs> fss(4);
  fss[0].drive = 0;
  fss[0].mountpoints = {"/", "/mnt/other subvolume"};
  fss[1].drive = 1;
  fss[1].mountpoints = {"/var/home"};
  fss[2].drive = 2;  // a RAID of two drives
  fss[2].mountpoints = {"/mnt/raid"};
  fss[3] = fss[2];
  fss[3].drive = 3;
  fss[3].repeated = true;
  r.put("/proc/self/mounts",
        "/dev/nvme0n1p2 / btrfs rw 0 0\n"
        "/dev/nvme0n1p2 /mnt/other\\040subvolume btrfs rw 0 0\n"
        "/dev/sda1 /var/home ext4 rw 0 0\n"
        "/dev/md0 /mnt/raid ext4 rw 0 0\n"
        "nas:/export /mnt/nas nfs4 rw 0 0\n"
        "tmpfs /tmp tmpfs rw 0 0\n");
  for (const char* folder : {"/var/home/user", "/var/homework", "/mnt/nas/folder", "/mnt/other subvolume/x",
                             "/mnt/raid/x", "/tmp/x", "/srv"})
    r.mkdir(folder);
  r.link("/home", "/var/home");
  const SysFs fs(r.root());
  const auto drives = [&](const std::string& folder) {
    std::string on;
    for (size_t d = 0; d < 4; d++)
      if (folderOnDrive(fs, fss, folder, d)) on += std::to_string(d);
    return on;
  };
  CHECK_EQ(drives("/srv"), std::string("0"));
  CHECK_EQ(drives("/"), std::string("0"));
  CHECK_EQ(drives("/mnt/other subvolume/x"), std::string("0"));
  CHECK_EQ(drives("/var/homework"), std::string("0"));
  CHECK_EQ(drives("/home/user"), std::string("1"));  // a link, to the other drive
  CHECK_EQ(drives("/mnt/raid/x"), std::string("23"));
  CHECK_EQ(drives("/mnt/nas/folder"), std::string());
  CHECK_EQ(drives("/tmp/x"), std::string());
  CHECK_EQ(drives("/missing"), std::string());
  // Unmounted meanwhile: the folder is on the drive of the root now.
  r.put("/proc/self/mounts", "/dev/nvme0n1p2 / btrfs rw 0 0\n");
  CHECK_EQ(drives("/var/home/user"), std::string("0"));
}

TEST(diskbench_reads_on_a_file) {
  test::FakeRoot r;
  const std::string path = makeDrive(r, "/dev/sdz", 8);
  std::string e;
  DiskTarget t = openDiskForReading(path, &e);
  CHECK(t.fd >= 0);
  CHECK_EQ(t.span, uint64_t{8} << 20);
  CHECK_EQ(t.logicalBlock, kDiskPage);
  for (const auto& spec : diskTests()) {
    if (spec.write) continue;
    const DiskSample s = runDiskTest(t, spec, 0.05, spec.sequential ? (uint64_t{7} << 20) : 1);
    CHECK(s.ok);
    CHECK(s.ops > 0);
    CHECK_EQ(s.bytes, s.ops * (spec.block ? spec.block : kDiskPage));
    CHECK(s.seconds >= 0.04);
    CHECK(s.latencyMax > 0 && s.latencySum >= s.latencyMax);
    if (spec.sequential) {
      CHECK_EQ(s.next % spec.block, uint64_t(0));
      CHECK(s.next < t.span);  // wrapped around the 8 MiB
    }
  }
  // Out of time before it begins (a computer so busy that the threads start
  // late): one operation each all the same, never a result out of nothing.
  const DiskSample late = runDiskTest(t, *diskSpec("read.rand.q32"), 0, 1);
  CHECK(late.ok);
  CHECK_EQ(late.ops, uint64_t(32));
  closeDiskTarget(t);
  CHECK_EQ(t.fd, -1);
  // Refused: nothing there, a directory, too small.
  CHECK(openDiskForReading(r.root() + "/dev/none", &e).fd < 0);
  CHECK_EQ(e, std::string("no such device"));
  CHECK(openDiskForReading(r.root() + "/dev", &e).fd < 0);
  r.put("/dev/tiny", "x");
  CHECK(openDiskForReading(r.root() + "/dev/tiny", &e).fd < 0);
}

TEST(diskbench_writes_check_what_they_wrote) {
  test::FakeRoot r;
  r.mkdir("/scratch");
  std::string e;
  DiskTarget t = openDiskScratch(r.root() + "/scratch", (uint64_t{16} << 20) + 12345, &e);
  CHECK(t.fd >= 0);
  CHECK_EQ(t.span, uint64_t{16} << 20);  // whole MiB
  // Created already deleted: the folder stays empty.
  CHECK(std::filesystem::is_empty(r.root() + "/scratch"));

  DiskPages written(t.span);
  CHECK(written.empty());
  const DiskSample seq = runDiskTest(t, *diskSpec("write.seq.q8"), 0.1, 0, nullptr, &written);
  CHECK(seq.ok);
  CHECK(seq.ops > 0);
  const DiskSample rnd = runDiskTest(t, *diskSpec("write.rand.q32"), 0.05, 99, nullptr, &written);
  CHECK(rnd.ok);
  CHECK(rnd.ops > 0);
  uint64_t pages = 0;
  for (size_t i = 0; i < written.size(); i++) pages += written.has(i) ? 1 : 0;
  CHECK(pages * kDiskPage >= std::min(seq.bytes, t.span));
  CHECK(written.has(1));
  const DiskSample good = verifyDiskScratch(t, written);
  CHECK(good.ok);
  CHECK_EQ(good.bytes, pages * kDiskPage);

  // One page overwritten behind the test's back is caught, by offset.
  void* p = nullptr;
  CHECK(::posix_memalign(&p, kDiskPage, kDiskPage) == 0);
  std::memset(p, 0xee, kDiskPage);
  CHECK(::pwrite(t.fd, p, kDiskPage, kDiskPage) == static_cast<ssize_t>(kDiskPage));
  std::free(p);
  const DiskSample bad = verifyDiskScratch(t, written);
  CHECK(!bad.ok);
  CHECK_EQ(bad.error, std::string("different data read back at byte 4096"));
  closeDiskTarget(t);

  // Random writes alone are checked too, and only them: what was never
  // written (or failed to be) is no fault of the drive.
  t = openDiskScratch(r.root() + "/scratch", uint64_t{16} << 20, &e);
  DiskPages few(t.span);
  std::vector<uint8_t> page(2 * kDiskPage);
  auto* aligned = page.data() + (kDiskPage - reinterpret_cast<uintptr_t>(page.data()) % kDiskPage);
  for (const uint64_t at : {uint64_t{7} * kDiskPage, uint64_t{8} * kDiskPage, uint64_t{3000} * kDiskPage}) {
    diskPattern(at, aligned, kDiskPage);
    CHECK(::pwrite(t.fd, aligned, kDiskPage, static_cast<off_t>(at)) == static_cast<ssize_t>(kDiskPage));
    few.mark(at, kDiskPage);
  }
  const DiskSample some = verifyDiskScratch(t, few);
  CHECK(some.ok);
  CHECK_EQ(some.ops, uint64_t(2));  // two next to each other are read at once
  CHECK_EQ(some.bytes, uint64_t(3) * kDiskPage);
  few.mark(uint64_t{100} * kDiskPage, kDiskPage);  // as if written, though it was not
  CHECK_EQ(verifyDiskScratch(t, few).error, std::string("different data read back at byte 409600"));
  closeDiskTarget(t);

  CHECK(openDiskScratch(r.root() + "/missing", uint64_t{16} << 20, &e).fd < 0);
  CHECK(openDiskScratch(r.root() + "/scratch", 1000, &e).fd < 0);
}

TEST(diskbench_helper_reads) {
  test::FakeRoot r;
  makeDrive(r, "/dev/sdz", 4);
  r.mkdir("/sys/block/sdz");
  makeDrive(r, "/dev/sdy", 4);  // no /sys/block entry: not a drive the kernel knows
  priv::Executor ex{SysFs(r.root())};
  const std::string answer = ex.handle("disk-read sdz read.seq.q8 30 0");
  CHECK(answer.rfind("ok ", 0) == 0);
  const auto s = parseDiskSample(answer.substr(3));
  CHECK(s.has_value());
  CHECK(s->ops > 0);
  CHECK(ex.handle("disk-read sdz read.access 20 5").rfind("ok ", 0) == 0);
  for (const char* bad :
       {"disk-read sdz write.seq.q8 30 0", "disk-read sdz read.seq.q8 5 0", "disk-read sdz read.seq.q8 3000 0",
        "disk-read sdz1 read.seq.q8 30 0", "disk-read sdy read.seq.q8 30 0", "disk-read ../sdz read.seq.q8 30 0",
        "disk-read sdz read.seq.q8 30", "disk-read sdz read.seq.q8 30 -1", "disk-read sdx read.seq.q8 30 0"})
    CHECK(ex.handle(bad).rfind("err ", 0) == 0);
}

TEST(diskbench_runner) {
  test::FakeRoot r;
  const std::string path = makeDrive(r, "/dev/sdz", 8);
  r.mkdir("/sys/block/sdz");
  r.mkdir("/scratch");
  DiskBenchConfig c;
  c.drive = "sdz";
  c.devicePath = path;
  for (const auto& s : diskTests()) c.tests.emplace_back(s.id);
  c.secondsPerTest = 0.05;
  c.writeDirectory = r.root() + "/scratch";
  c.writeBytes = uint64_t{16} << 20;
  DiskBenchRunner runner;
  CHECK(runner.start(c));
  while (runner.running()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  const auto results = runner.results();
  CHECK_EQ(results.size(), diskTests().size());
  for (const auto& res : results) {
    CHECK(res.sample.ok);
    CHECK(res.sample.ops > 0);
    CHECK(!res.viaHelper);
  }
  CHECK(!runner.verifyFailed());
  CHECK(runner.error().empty());
  CHECK_EQ(runner.progress().done, 9);
  CHECK(std::filesystem::is_empty(r.root() + "/scratch"));

  // No folder: the write tests are dropped; none left: refused.
  c.writeDirectory.clear();
  c.tests = {"write.seq.q8"};
  std::string e;
  CHECK(!runner.start(c, &e));

  // A drive the user may not read goes through the helper, if there is one.
  if (::geteuid() != 0) {
    CHECK(::chmod(path.c_str(), 0) == 0);
    c.tests = {"read.seq.q8", "read.seq.q1", "read.rand.q1"};
    c.secondsPerTest = 0.1;  // the shortest a test may be
    CHECK(runner.start(c));
    while (runner.running()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    CHECK_EQ(runner.results().size(), size_t(3));
    CHECK(!runner.results()[0].sample.ok);  // no helper: the reason is kept
    CHECK_EQ(runner.error(), std::string(std::strerror(EACCES)));

    CHECK(::chmod(path.c_str(), 0644) == 0);  // the "helper" below reads as the owner
    auto ex = std::make_shared<priv::Executor>(SysFs(r.root()));
    CHECK(::chmod(path.c_str(), 0) == 0);
    std::vector<std::string> sent;
    c.helper = [&](const std::string& request, std::string* error) -> std::optional<std::string> {
      sent.push_back(request);
      ::chmod(path.c_str(), 0644);
      const std::string a = ex->handle(request);
      ::chmod(path.c_str(), 0);
      if (a.rfind("ok ", 0) == 0) return a.substr(3);
      *error = a;
      return std::nullopt;
    };
    CHECK(runner.start(c));
    while (runner.running()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    const auto via = runner.results();
    CHECK_EQ(via.size(), size_t(3));
    for (const auto& res : via) {
      CHECK(res.sample.ok);
      CHECK(res.viaHelper);
      CHECK(res.sample.ops > 0);
    }
    CHECK(sent.size() >= 3);
    CHECK_EQ(sent[0], std::string("disk-read sdz read.seq.q8 100 0"));
    ::chmod(path.c_str(), 0644);
  }
}
