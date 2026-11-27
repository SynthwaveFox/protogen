// RemoteTest: checks the 433 MHz receiver and shows which fob button lands on which output.
//
// Wiring (receiver -> shield):
//   +V  -> 3V        GND -> ground
//   D0  -> pin 0     D1  -> pin 1
//   D2  -> pin 4     D3  -> pin 5
//   VT  -> not connected
//
// Upload, open Tools > Serial Monitor (115200), press each fob button.
// Write down which button (A/B/C/D) shows up on which output; ProtoFace needs that mapping.

const int   PINS[4]  = { 0, 1, 4, 5 };
const char* NAMES[4] = { "D0 (pin 0)", "D1 (pin 1)", "D2 (pin 4)", "D3 (pin 5)" };

bool     down[4];
uint32_t since[4];
uint32_t lastAlive = 0;

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 4; i++) {
    pinMode(PINS[i], INPUT_PULLDOWN);   // receiver outputs go HIGH while a button is held
    down[i] = false;
  }
  while (!Serial && millis() < 4000) {}
  Serial.println();
  Serial.println("RemoteTest ready. Press each button on the fob.");
  Serial.println("Pairing: press the receiver's small button once (LED on), then any fob button.");
  for (int i = 0; i < 4; i++) {
    Serial.print("  "); Serial.print(NAMES[i]);
    Serial.println(digitalRead(PINS[i]) ? "  is HIGH at start (stuck? check wiring / toggle mode)" : "  ok (low)");
  }
}

void loop() {
  uint32_t now = millis();
  for (int i = 0; i < 4; i++) {
    bool d = digitalRead(PINS[i]) == HIGH;
    if (d != down[i]) {
      if (d) {
        Serial.print(NAMES[i]); Serial.println("  PRESSED");
      } else {
        Serial.print(NAMES[i]); Serial.print("  released after ");
        Serial.print(now - since[i]); Serial.println(" ms");
      }
      down[i] = d;
      since[i] = now;
    }
  }
  // If a button stays HIGH after you let go, the receiver is in toggle or latched mode.
  if (now - lastAlive > 10000) {
    lastAlive = now;
    Serial.println("(listening...)");
  }
  delay(5);
}
