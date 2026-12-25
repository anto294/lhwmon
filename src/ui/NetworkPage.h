#pragma once

#include <QString>
#include <memory>
#include <vector>

#include "Network.h"
#include "SystemProfile.h"
#include "Widgets.h"

struct Snapshot;
struct NetSample;
class QLabel;

// Network page, in tabs: Overview (how the machine reaches the internet,
// then per adapter: download / upload speed, Wi-Fi signal, link speed, its
// addresses), and in Expert mode Addresses (every interface, VPNs and
// containers included) and Adapters (hardware, driver, link details, Wi-Fi
// rates, traffic since the link came up).
class NetworkPage : public TabbedPage {
  Q_OBJECT
 public:
  explicit NetworkPage(const SystemProfile& profile, QWidget* parent = nullptr);
  ~NetworkPage() override;
  void onSnapshot(const Snapshot& s);
  void setExpert(bool expert);
  // The profile has other interfaces than before.
  void interfacesChanged();

  // "Intel Corporation Ethernet Controller I225-V", or a generic name.
  static QString adapterTitle(const lhw::NetInterface& n);
  // "Ethernet", "Wi-Fi", "Bridge", "VPN tunnel", ... in the UI language.
  static QString kindName(const std::string& kind);
  // Bits per second from bytes per second: "940 Mbit/s", "12.5 kbit/s".
  static QString bitRate(double bytesPerSecond);
  // A link speed in Mbit/s: "2.5 Gbit/s", "100 Mbit/s".
  static QString linkSpeed(int mbps);
  // "Excellent", "Good", "Fair", "Weak" for a Wi-Fi signal in dBm.
  static QString signalWord(double dbm);
  // "Wi-Fi 6 (802.11ax)"; `sixGHz` turns Wi-Fi 6 into 6E.
  static QString wifiStandard(int generation, bool sixGHz);
  // "1201 Mbit/s · Wi-Fi 6, 2 streams, MCS 11, 80 MHz".
  static QString wifiRateText(const lhw::WifiRate& r, bool sixGHz);

 private:
  struct View;
  // One for each interface of the profile; those that were there keep their charts.
  std::vector<std::unique_ptr<View>> makeViews() const;
  QWidget* buildOverview();
  QWidget* buildAddresses();
  QWidget* buildAdapters();
  void updateOverview(View& v, const NetSample& x, const Snapshot& s);
  void updateDetails(View& v, const NetSample& x);

  const SystemProfile& profile_;
  std::vector<std::unique_ptr<View>> views_;  // per SystemProfile::networks
  LiveInfoCard* connection_ = nullptr;
  int overviewTab_ = -1, addressesTab_ = -1, adaptersTab_ = -1;
};
