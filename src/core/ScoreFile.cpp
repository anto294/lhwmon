#include "ScoreFile.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <vector>

#include "Format.h"
#include "Json.h"
#include "Remote.h"
#include "Report.h"
#include "ScoreSeal.h"
#include "SysFs.h"

namespace lhw {

namespace {

constexpr const char* kFormat = "lhwmon-score";
// Where the seal begins: what comes before it, this line break included, is
// what it signs. No text can hold it, since JSON has no line breaks in them.
constexpr std::string_view kSealLine = "\n \"seal\": ";
constexpr size_t kLongestText = 160;

std::string number(double v) {
  char out[64];
  const auto [end, error] = std::to_chars(out, out + sizeof out, v, std::chars_format::fixed);
  return error == std::errc() ? std::string(out, end) : "0";
}
std::string quoted(const std::string& s) { return "\"" + escapeJson(validUtf8(s)) + "\""; }
std::string yesNo(bool b) { return b ? "true" : "false"; }

// Only as base64Encode() writes it: the last letter has bits that say nothing,
// and changing them would make another file of the same one.
std::string strictBase64(const std::string& text) {
  std::string bytes = base64Decode(text);
  return base64Encode(bytes) == text ? bytes : std::string();
}
template <size_t N>
bool fromBase64(const std::string& text, std::array<uint8_t, N>& out) {
  const std::string bytes = strictBase64(text);
  if (bytes.size() != N) return false;
  std::copy(bytes.begin(), bytes.end(), out.begin());
  return true;
}
std::string toText(const Ed25519Key& key) { return {key.begin(), key.end()}; }

std::string sealText(const std::string& key, const std::string& certificate, const std::string& signature) {
  return " \"seal\": {\"key\": \"" + key + "\", \"certificate\": \"" + certificate + "\", \"signature\": \"" +
         signature + "\"}\n}\n";
}

ScoreSeal checkSeal(std::string_view text, const JsonValue& file, const ScoreSoftware& software,
                    const Ed25519Key* authority) {
  const JsonValue* seal = file.find("seal");
  if (!seal) return ScoreSeal::None;
  const std::string key = seal->text("key"), certificate = seal->text("certificate"),
                    signature = seal->text("signature");
  // The seal, and nothing but the seal, after what it signs.
  const size_t at = text.rfind(kSealLine);
  if (at == std::string_view::npos || text.substr(at + 1) != sealText(key, certificate, signature))
    return ScoreSeal::Broken;
  Ed25519Key k{};
  if (!fromBase64(key, k)) return ScoreSeal::Broken;
  const bool ours = authority && ed25519Verify(scoreCertificateText(software.version, software.package, k),
                                               strictBase64(certificate), *authority);
  const bool untouched = ed25519Verify(text.substr(0, at + 1), strictBase64(signature), k);
  return ours && untouched ? ScoreSeal::Good : ScoreSeal::Broken;
}

// What somebody else wrote is shown to people: not too long, and no more than
// one line of it.
std::string shown(const std::string& s) {
  std::string out = validUtf8(s);
  for (char& c : out)
    if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) c = ' ';
  if (out.size() > kLongestText) out = validUtf8(out.substr(0, kLongestText));
  return trim(out);
}
int count(const JsonValue& v, const char* name) {
  const double n = v.value(name);
  return n >= 0 && n <= 1e6 ? static_cast<int>(n) : 0;
}

bool readRounds(const JsonValue* v, ScoreRounds& out) {
  if (!v || v->kind != JsonValue::Kind::Object) return false;
  std::vector<std::string> ids{kScoreClock};
  for (const ScoreMeasure& m : scoreMeasures()) ids.push_back(m.id);
  for (const std::string& id : ids) {
    const JsonValue* list = v->find(id);
    if (!list || list->items.size() != static_cast<size_t>(kScoreRounds)) return false;
    std::vector<double>& rounds = out[id];
    for (const JsonValue& item : list->items) {
      if (item.kind != JsonValue::Kind::Number || !(item.number > 0) || item.number > 1e12) return false;
      rounds.push_back(item.number);
    }
  }
  return true;
}

}  // namespace

const Ed25519Key* scoreAuthority() {
  // packaging/score/authority.pub, see ci/test-score-seal.sh.
  static constexpr Ed25519Key kAuthority{0x76, 0x95, 0xae, 0x0d, 0xf1, 0x26, 0x41, 0x60, 0xb3, 0x04, 0x05,
                                         0xf3, 0xd3, 0xdb, 0x13, 0xf2, 0x90, 0x71, 0x5b, 0x11, 0x21, 0x1a,
                                         0x85, 0x9b, 0x02, 0x1e, 0x5a, 0xad, 0x65, 0xee, 0x62, 0x72};
  return &kAuthority;
}

const ScoreSealer* scoreSealer() {
  static const std::optional<ScoreSealer> sealer = parseScoreSealer(LHWMON_SCORE_SEAL);
  return sealer ? &*sealer : nullptr;
}

std::string scoreCertificateText(const std::string& version, const std::string& package, const Ed25519Key& key) {
  return "lhwmon score key\n" + version + "\n" + package + "\n" + base64Encode(toText(key)) + "\n";
}

std::optional<ScoreSealer> parseScoreSealer(const std::string& text) {
  std::vector<std::string> parts(1);
  for (const char c : text) {
    if (c == ':')
      parts.emplace_back();
    else
      parts.back() += c;
  }
  ScoreSealer s;
  if (parts.size() != 4 || parts[0].empty() || parts[1].empty() || !fromBase64(parts[2], s.seed)) return std::nullopt;
  s.version = parts[0];
  s.package = parts[1];
  s.certificate = strictBase64(parts[3]);
  if (s.certificate.size() != 64) return std::nullopt;
  return s;
}

std::string writeScore(ScoreRun run, const ScoreSealer* sealer) {
  if (sealer) {
    run.software.version = sealer->version;
    run.software.package = sealer->package;
  }
  std::string out = "{\n \"format\": " + quoted(kFormat) + ",\n \"scale\": " + quoted(run.scale) +
                    ",\n \"month\": " + quoted(run.month) + ",\n";
  if (const auto p = scorePoints(run.rounds)) {
    const auto points = [](double v) { return std::to_string(std::lround(v)); };
    out += " \"points\": {\"total\": " + points(p->total) + ", \"one_core\": " + points(p->parts[0]) +
           ", \"all_cores\": " + points(p->parts[1]) + ", \"memory\": " + points(p->parts[2]) + "},\n";
  }
  // In lines that fit a window: people look at them before they save the file.
  const ScoreComputer& c = run.computer;
  out += " \"computer\": {\n  \"processor\": " + quoted(c.processor) +
         ",\n  \"sockets\": " + std::to_string(c.sockets) + ", \"cores\": " + std::to_string(c.cores) +
         ", \"threads\": " + std::to_string(c.threads) + ",\n  \"memory\": " + quoted(c.memory) +
         ",\n  \"model\": " + quoted(c.model) + "},\n";
  const ScoreSoftware& s = run.software;
  out += " \"software\": {\n  \"lhwmon\": " + quoted(s.version) + ", \"package\": " + quoted(s.package) +
         ", \"code\": " + quoted(s.code) + ",\n  \"system\": " + quoted(s.system) +
         ", \"kernel\": " + quoted(s.kernel) + "},\n";
  const ScoreConditions& k = run.conditions;
  out += " \"conditions\": {\n  \"others\": " + number(k.others) + ", \"used\": " + std::to_string(k.used) +
         ", \"present\": " + std::to_string(k.present) + ", \"granted\": " + number(k.granted) +
         ",\n  \"large_pages\": " + yesNo(k.largePages) + ", \"virtual_machine\": " + yesNo(k.virtualMachine) +
         ",\n  \"battery\": " + yesNo(k.battery) + ", \"clocks_agree\": " + yesNo(k.clocksAgree) +
         ", \"counter_mhz\": " + number(k.counterMhz) + ",\n  \"governor\": " + quoted(k.governor) +
         ", \"preference\": " + quoted(k.preference) + ", \"profile\": " + quoted(k.profile) + "},\n";
  out += " \"rounds\": {";
  const auto rounds = [&](const std::string& id, bool first) {
    const auto it = run.rounds.find(id);
    if (it == run.rounds.end()) return;
    out += (first ? "\n  " : ",\n  ") + quoted(id) + ": [";
    for (size_t i = 0; i < it->second.size(); i++) out += (i ? ", " : "") + number(it->second[i]);
    out += "]";
  };
  rounds(kScoreClock, true);
  for (const ScoreMeasure& m : scoreMeasures()) rounds(m.id, false);
  out += "}";
  if (!sealer) return out + "\n}\n";
  out += ",\n";
  const std::string signature = ed25519Sign(out, sealer->seed);
  return out + sealText(base64Encode(toText(ed25519PublicKey(sealer->seed))), base64Encode(sealer->certificate),
                        base64Encode(signature));
}

std::optional<ScoreReading> readScore(std::string_view text, const Ed25519Key* authority, ScoreReadError* error) {
  const auto refuse = [error](ScoreReadError why) {
    if (error) *error = why;
    return std::nullopt;
  };
  if (error) *error = ScoreReadError::None;
  if (text.size() > kLargestScoreFile) return refuse(ScoreReadError::NotAScore);
  const auto file = parseJson(text);
  if (!file || file->text("format") != kFormat) return refuse(ScoreReadError::NotAScore);
  if (file->text("scale") != kScoreScale) return refuse(ScoreReadError::OtherScale);

  ScoreReading r;
  const JsonValue* computer = file->find("computer");
  const JsonValue* software = file->find("software");
  const JsonValue* conditions = file->find("conditions");
  if (!computer || !software || !conditions || !readRounds(file->find("rounds"), r.run.rounds))
    return refuse(ScoreReadError::Damaged);
  const auto points = scorePoints(r.run.rounds);
  if (!points) return refuse(ScoreReadError::Damaged);
  r.points = *points;

  const std::string month = file->text("month");
  const bool isMonth = month.size() == 7 && month[4] == '-' && std::all_of(month.begin(), month.end(), [](char c) {
                         return c == '-' || (c >= '0' && c <= '9');
                       });
  r.run.month = isMonth ? month : "";
  ScoreComputer& c = r.run.computer;
  c.processor = shown(computer->text("processor"));
  c.sockets = count(*computer, "sockets");
  c.cores = count(*computer, "cores");
  c.threads = count(*computer, "threads");
  c.memory = shown(computer->text("memory"));
  c.model = shown(computer->text("model"));
  ScoreSoftware& s = r.run.software;
  s.version = software->text("lhwmon");
  s.package = software->text("package");
  r.seal = checkSeal(text, *file, s, authority);
  s.version = shown(s.version);
  s.package = shown(s.package);
  s.code = shown(software->text("code"));
  s.system = shown(software->text("system"));
  s.kernel = shown(software->text("kernel"));
  // What is not said counts against it.
  ScoreConditions& k = r.run.conditions;
  k.others = conditions->value("others", 100);
  k.used = count(*conditions, "used");
  k.present = count(*conditions, "present");
  k.granted = conditions->value("granted");
  k.largePages = conditions->flag("large_pages");
  k.virtualMachine = conditions->flag("virtual_machine", true);
  k.battery = conditions->flag("battery", true);
  k.clocksAgree = conditions->flag("clocks_agree");
  k.counterMhz = conditions->value("counter_mhz");
  k.governor = shown(conditions->text("governor"));
  k.preference = shown(conditions->text("preference"));
  k.profile = shown(conditions->text("profile"));
  r.addsUp = scoreAddsUp(r.run);
  return r;
}

bool scoreAddsUp(const ScoreRun& run) {
  const auto best = [&run](const std::string& id) {
    const ScoreMeasure* m = scoreMeasure(id);
    const auto it = run.rounds.find(id);
    return m && it != run.rounds.end() ? scoreBest(*m, it->second) : 0;
  };
  const auto clock = run.rounds.find(kScoreClock);
  if (clock == run.rounds.end() || clock->second.empty()) return false;
  const double mhz = *std::max_element(clock->second.begin(), clock->second.end());
  if (mhz < 100 || mhz > 10000) return false;
  if (run.conditions.used < 1) return false;

  size_t still = 0, all = 0;  // measures without the least change from round to round
  for (const ScoreMeasure& m : scoreMeasures()) {
    const auto it = run.rounds.find(m.id);
    if (it == run.rounds.end() || it->second.empty()) return false;
    const auto [low, high] = std::minmax_element(it->second.begin(), it->second.end());
    all++;
    if (*low == *high) still++;
  }
  if (still > all / 2) return false;
  for (int t = 0; t < kScoreTasks; t++) {
    const std::string name = scoreTaskName(static_cast<ScoreTask>(t));
    const double one = best("one." + name), every = best("all." + name);
    if (every > one * run.conditions.used * 1.3 || every < one * 0.5) return false;
  }
  // The smallest walk stays in the first cache, the longest goes out to the memory.
  return best(scoreWalkId(kScoreWalks.front())) <= best(scoreWalkId(kScoreWalks.back()));
}

}  // namespace lhw
