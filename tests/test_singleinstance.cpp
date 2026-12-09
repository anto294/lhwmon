#include <poll.h>

#include <filesystem>
#include <fstream>

#include "SingleInstance.h"
#include "TestSupport.h"

using namespace lhw;

TEST(instance_request_round_trip) {
  InstanceRequest r;
  r.page = "sensors";
  r.activationToken = "abc\n123";
  const InstanceRequest back = decodeInstanceRequest(encodeInstanceRequest(r));
  CHECK_EQ(back.page, std::string("sensors"));
  CHECK_EQ(back.activationToken, std::string("abc123"));  // one line, never a new key
  const InstanceRequest plain = decodeInstanceRequest(encodeInstanceRequest({}));
  CHECK(plain.page.empty());
  CHECK(plain.activationToken.empty());
  CHECK(decodeInstanceRequest("junk\nother=1\npage=x=y\n").page == "x=y");
}

TEST(single_instance_first_and_other) {
  test::FakeRoot dir;
  SingleInstance first(dir.root(), "app");
  CHECK(first.start() == SingleInstance::Role::First);
  CHECK(first.listenFd() >= 0);
  CHECK((std::filesystem::status(first.socketPath()).permissions() & std::filesystem::perms::others_all) ==
        std::filesystem::perms::none);
  CHECK(!first.receive().has_value());  // nobody has asked yet

  SingleInstance other(dir.root(), "app");
  CHECK(other.start() == SingleInstance::Role::Other);
  CHECK(other.send("show\npage=gpu\n", 1000));
  pollfd p{first.listenFd(), POLLIN, 0};
  CHECK_EQ(::poll(&p, 1, 1000), 1);
  const auto got = first.receive();
  CHECK(got.has_value());
  CHECK_EQ(decodeInstanceRequest(got.value_or("")).page, std::string("gpu"));

  // Once the first lets go, the next copy is the first.
  first.release();
  CHECK(!std::filesystem::exists(first.socketPath()));
  CHECK(!other.send("show\n", 100));
  SingleInstance next(dir.root(), "app");
  CHECK(next.start() == SingleInstance::Role::First);
}

TEST(single_instance_stale_socket) {
  // A copy that crashed leaves its socket file, never its lock.
  test::FakeRoot dir;
  std::ofstream(dir.root() + "/app.socket") << "left over";
  SingleInstance first(dir.root(), "app");
  CHECK(first.start() == SingleInstance::Role::First);
  CHECK(first.listenFd() >= 0);
  SingleInstance other(dir.root(), "app");
  CHECK(other.start() == SingleInstance::Role::Other);
  CHECK(other.send("show\n", 1000));
}

TEST(single_instance_unavailable) {
  SingleInstance missing("/nonexistent-lhwmon-dir", "app");
  CHECK(missing.start() == SingleInstance::Role::Unavailable);
  SingleInstance tooLong("/tmp/" + std::string(200, 'x'), "app");
  CHECK(tooLong.start() == SingleInstance::Role::Unavailable);
}
