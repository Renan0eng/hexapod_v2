#include <PS4Controller.h>
#include <Adafruit_PWMServoDriver.h>

// =================================================================
// CONFIGURAÇÕES DO PROJETO
// =================================================================
Adafruit_PWMServoDriver pca1 = Adafruit_PWMServoDriver(0x40);
Adafruit_PWMServoDriver pca2 = Adafruit_PWMServoDriver(0x41);

#define SERVO_FREQ 50
#define SERVOMIN_PULSE 150
#define SERVOMAX_PULSE 600

// --- Definições dos botões ---
#define BUTTON_RIGHT     (1 << 0)
#define BUTTON_DOWN      (1 << 1)
#define BUTTON_UP        (1 << 2)
#define BUTTON_LEFT      (1 << 3)
#define BUTTON_SQUARE    (1 << 4)
#define BUTTON_CROSS     (1 << 5)
#define BUTTON_CIRCLE    (1 << 6)
#define BUTTON_TRIANGLE  (1 << 7)
#define BUTTON_L1        (1 << 8)
#define BUTTON_R1        (1 << 9)
#define BUTTON_SHARE     (1 << 10)
#define BUTTON_OPTIONS   (1 << 11)
#define BUTTON_L3        (1 << 12)
#define BUTTON_R3        (1 << 13)
#define BUTTON_PS        (1 << 14)
#define BUTTON_TOUCHPAD  (1 << 15)

// Filas FreeRTOS
QueueHandle_t controlQueue;
QueueHandle_t logQueue;

// =================================================================
// FUNÇÕES DE SERVOS
// =================================================================
void setServoAngle(Adafruit_PWMServoDriver &pca, uint8_t servoNum, int angle, int pca_id) {
  angle = constrain(angle, 0, 180);
  int pulse = map(angle, 0, 180, SERVOMIN_PULSE, SERVOMAX_PULSE);
  pca.setPWM(servoNum, 0, pulse);
}

// --- FUNÇÕES DE MOVIMENTO ---
void commandGoHome() {
  Serial.println("[AÇÃO] Retornando à posição inicial (Home)...");
  for (uint8_t i = 0; i < 16; i++) {
    setServoAngle(pca1, i, 90, 1);
    setServoAngle(pca2, i, 90, 2);
  }
}

void commandWalkForward() {
  Serial.println("[AÇÃO] Andando para frente...");
  setServoAngle(pca1, 0, 120, 1);
  setServoAngle(pca2, 1, 60, 2);
  delay(150);
  setServoAngle(pca1, 0, 90, 1);
  setServoAngle(pca2, 1, 90, 2);

  setServoAngle(pca1, 1, 120, 1);
  setServoAngle(pca2, 0, 60, 2);
  delay(150);
  setServoAngle(pca1, 1, 90, 1);
  setServoAngle(pca2, 0, 90, 2);
}

void commandWalkBackward() {
  Serial.println("[AÇÃO] Andando para trás...");
  setServoAngle(pca1, 0, 60, 1);
  setServoAngle(pca2, 1, 120, 2);
  delay(150);
  setServoAngle(pca1, 0, 90, 1);
  setServoAngle(pca2, 1, 90, 2);

  setServoAngle(pca1, 1, 60, 1);
  setServoAngle(pca2, 0, 120, 2);
  delay(150);
  setServoAngle(pca1, 1, 90, 1);
  setServoAngle(pca2, 0, 90, 2);
}

void commandTurnLeft() {
  Serial.println("[AÇÃO] Virando para a esquerda...");
  setServoAngle(pca1, 0, 120, 1);
  setServoAngle(pca2, 0, 120, 2);
  setServoAngle(pca1, 1, 60, 1);
  setServoAngle(pca2, 1, 60, 2);
  delay(200);
  commandGoHome();
}

void commandTurnRight() {
  Serial.println("[AÇÃO] Virando para a direita...");
  setServoAngle(pca1, 1, 120, 1);
  setServoAngle(pca2, 1, 120, 2);
  setServoAngle(pca1, 0, 60, 1);
  setServoAngle(pca2, 0, 60, 2);
  delay(200);
  commandGoHome();
}

// =================================================================
// ESTRUTURA DE DADOS
// =================================================================
struct SensorData {
  int lx, ly, rx, ry, l2, r2;
  int gx, gy, gz;
  int ax, ay, az;
  uint16_t buttons;
};

uint16_t readButtons() {
  uint16_t b = 0;
  if (PS4.Right())    b |= BUTTON_RIGHT;
  if (PS4.Down())     b |= BUTTON_DOWN;
  if (PS4.Up())       b |= BUTTON_UP;
  if (PS4.Left())     b |= BUTTON_LEFT;
  if (PS4.Square())   b |= BUTTON_SQUARE;
  if (PS4.Cross())    b |= BUTTON_CROSS;
  if (PS4.Circle())   b |= BUTTON_CIRCLE;
  if (PS4.Triangle()) b |= BUTTON_TRIANGLE;
  if (PS4.L1())       b |= BUTTON_L1;
  if (PS4.R1())       b |= BUTTON_R1;
  if (PS4.Share())    b |= BUTTON_SHARE;
  if (PS4.Options())  b |= BUTTON_OPTIONS;
  if (PS4.L3())       b |= BUTTON_L3;
  if (PS4.R3())       b |= BUTTON_R3;
  if (PS4.PSButton()) b |= BUTTON_PS;
  if (PS4.Touchpad()) b |= BUTTON_TOUCHPAD;
  return b;
}

// =================================================================
// TAREFA DE CONTROLE
// =================================================================
int movimento = 0;  // 0 = parado, 1 = frente, -1 = trás, 2 = esquerda, 3 = direita

void logTask(void *pvParameters) {
  SensorData data;
  uint16_t last_buttons = 0;
  const int DEADZONE = 60;

  while (true) {
    if (xQueueReceive(logQueue, &data, portMAX_DELAY) == pdTRUE) {
      uint16_t pressed_buttons = (data.buttons ^ last_buttons) & data.buttons;

      // --- BOTÃO CROSS (Home) ---
      if (pressed_buttons & BUTTON_CROSS) {
        commandGoHome();
        movimento = 0;
      }

      // --- MOVIMENTO CONTÍNUO ---
      if (data.buttons & BUTTON_UP || data.ly > DEADZONE) {
        movimento = 1; // frente
      } 
      else if (data.buttons & BUTTON_DOWN || data.ly < -DEADZONE) {
        movimento = -1; // trás
      }
      else if (data.buttons & BUTTON_LEFT || data.lx < -DEADZONE) {
        movimento = 2; // esquerda
      }
      else if (data.buttons & BUTTON_RIGHT || data.lx > DEADZONE) {
        movimento = 3; // direita
      }
      else {
        movimento = 0; // soltei → parar
      }

      // --- EXECUTAR MOVIMENTO ---
      if (movimento == 1) commandWalkForward();
      else if (movimento == -1) commandWalkBackward();
      else if (movimento == 2) commandTurnLeft();
      else if (movimento == 3) commandTurnRight();

      // --- PAN/TILT ---
      if (abs(data.rx) > DEADZONE || abs(data.ry) > DEADZONE) {
        int pan = map(data.rx, -127, 127, 0, 180);
        int tilt = map(data.ry, -127, 127, 180, 0);
        setServoAngle(pca1, 10, pan, 1);
        setServoAngle(pca1, 11, tilt, 1);
      }

      last_buttons = data.buttons;
    }
  }
}

// =================================================================
// SETUP E LOOP
// =================================================================
void setup() {
  Serial.begin(115200);
  logQueue = xQueueCreate(20, sizeof(SensorData));
  Serial.println("Iniciando sistema com FreeRTOS...");

  Wire.begin();
  pca1.begin();
  pca2.begin();
  pca1.setPWMFreq(SERVO_FREQ);
  pca2.setPWMFreq(SERVO_FREQ);

  controlQueue = xQueueCreate(10, sizeof(SensorData));
  xTaskCreatePinnedToCore(logTask, "LogTask", 4096, NULL, 1, NULL, 0);

  PS4.begin();
  PS4.setLed(0, 255, 0);
}

void loop() {
  if (PS4.isConnected()) {
    SensorData data;
    data.lx = PS4.LStickX();
    data.ly = PS4.LStickY();
    data.rx = PS4.RStickX();
    data.ry = PS4.RStickY();
    data.l2 = PS4.L2Value();
    data.r2 = PS4.R2Value();
    data.gx = PS4.GyrX();
    data.gy = PS4.GyrY();
    data.gz = PS4.GyrZ();
    data.ax = PS4.AccX();
    data.ay = PS4.AccY();
    data.az = PS4.AccZ();
    data.buttons = readButtons();
    xQueueSend(logQueue, &data, 0);
  }
  delay(10); // ~100 Hz
}
