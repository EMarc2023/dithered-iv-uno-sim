// Host simulation: runs src/main.cpp unmodified against mock hardware (test/mock/).
// Build: g++ -std=c++17 -Wall -I../mock -o sim sim.cpp && ./sim      (run from test/simulations/)
#include "../../src/main.cpp"  // NOLINT(bugprone-suspicious-include): the sketch is included on purpose
#include <vector>
float g_sensorC = 0;
SerialMock Serial;

int main() {
  setup();
  std::vector<std::pair<const char *, float>> in = {
      {"normal", 25.0625f}, {"room", 23.4f},           {"negative", -5.5f},        {"zero", 0.0f},
      {"hot", 100.25f},     {"disconnected", -127.0f}, {"power-on default", 85.0f}};
  printf("%-18s | %-9s | %-16s | %-16s | %s\n", "case", "input C", "LCD line 1", "LCD line 2", "Serial");
  printf("-------------------+-----------+------------------+------------------+----------------\n");
  for (const auto &t : in) {
    g_sensorC = t.second;
    Serial.out.clear();
    mock_advance_us(500000);
    loop();  // 500 ms: too early, must print nothing
    bool early = !Serial.out.empty();
    mock_advance_us(500000);
    loop();  // 1000 ms: the read fires
    std::string s = Serial.out;
    if (!s.empty()) s.pop_back();
    printf("%-18s | %9.4f | [%s] | [%s] | %s%s\n", t.first, t.second, lcd.rows[0].c_str(), lcd.rows[1].c_str(),
           s.c_str(), early ? " (EARLY READ!)" : "");
  }
}
