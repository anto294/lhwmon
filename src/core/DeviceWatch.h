#pragma once

#include <cstddef>
#include <string>

#include "SysFs.h"

namespace lhw {

// Notices what is plugged in, removed or mounted while lhwmon runs, from a
// few small files, so that the lists of devices are read again only then.
//
// A device is not complete when it appears: its driver, udev (names, file
// systems) and the desktop (which mounts a drive) take their time, and not
// all of it shows here. So a list that changed is due again a little later.
class DeviceWatch {
 public:
  // The lists to read again.
  struct Due {
    bool chips = false;     // the hwmon chips
    bool drives = false;    // drives, partitions, what is mounted
    bool networks = false;  // interfaces
    bool pci = false;
    bool monitors = false;
  };
  // `now` in seconds, of a clock that never goes back. The first call only
  // takes note of how things are: to be made before the lists are read, or
  // what changes meanwhile is missed.
  Due check(const SysFs& fs, double now);

 private:
  class Group {
   public:
    bool due(std::string state, double now);

   private:
    bool known_ = false;
    std::string state_;
    double changed_ = 0;
    size_t looks_ = ~size_t{0};  // how many times it was due again since
  };
  Group chips_, drives_, networks_, pci_, monitors_;
  double monitorsAt_ = 0;  // when they were looked at
  std::string monitorsState_;
};

}  // namespace lhw
