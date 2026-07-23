#include <Servo.h>

// ==================== 引脚定义 ====================
#define PS2_DAT  12
#define PS2_CMD  11
#define PS2_CLK  13
#define PS2_SEL  10

#define SERVO_LEFT  3   // 左舵机
#define SERVO_RIGHT 5   // 右舵机
#define RELAY_PIN  9    

// ==================== 全速参数 ====================
int deadzone = 20;
int servoCenter = 90;   // 舵机中位
int servoRange = 90;    // 硬件极限全速

Servo leftServo;
Servo rightServo;
bool relayState = LOW;

// ==================== 初始化 ====================
void setup() {
  Serial.begin(9600);
  
  pinMode(PS2_CMD, OUTPUT);
  pinMode(PS2_DAT, INPUT);
  pinMode(PS2_CLK, OUTPUT);
  pinMode(PS2_SEL, OUTPUT);
  digitalWrite(PS2_SEL, HIGH);
  digitalWrite(PS2_CLK, HIGH);

  leftServo.attach(SERVO_LEFT);
  rightServo.attach(SERVO_RIGHT);
  controlServos(servoCenter, servoCenter);
  
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, relayState);

  delay(100);
  initPS2AnalogMode();
  
  Serial.println("============================");
  Serial.println("✅ 已恢复纯摇杆控制(无方向键)");
  Serial.println("左摇杆前后→左轮  |  右摇杆前后→右轮");
  Serial.println("△开继电器 ×关继电器 □舵机归中");
  Serial.println("============================");
}

byte transferByte(byte data) {
  byte result = 0;
  for (int i = 0; i < 8; i++) {
    digitalWrite(PS2_CMD, (data & (1 << i)) ? HIGH : LOW);
    digitalWrite(PS2_CLK, LOW);
    delayMicroseconds(10);
    if (digitalRead(PS2_DAT)) result |= (1 << i);
    digitalWrite(PS2_CLK, HIGH);
    delayMicroseconds(10);
  }
  return result;
}

void initPS2AnalogMode() {
  digitalWrite(PS2_SEL, LOW);
  transferByte(0x01);
  transferByte(0x42);
  transferByte(0x00);
  transferByte(0x00);
  transferByte(0x00);
  transferByte(0x00);
  transferByte(0x00);
  transferByte(0x00);
  transferByte(0x00);
  digitalWrite(PS2_SEL, HIGH);
  delay(20);
}

bool readPS2Data(byte* data) {
  byte temp[9] = {0};
  digitalWrite(PS2_SEL, LOW);
  transferByte(0x01);
  temp[0] = transferByte(0x42);
  for (int i = 1; i < 9; i++) {
    temp[i] = transferByte(0x00);
  }
  digitalWrite(PS2_SEL, HIGH);

  if (temp[1] != 0x5A) return false;
  for (int i = 0; i < 9; i++) data[i] = temp[i];
  return true;
}

void controlServos(int leftPos, int rightPos) {
  if (abs(leftPos - servoCenter) < deadzone) leftPos = servoCenter;
  if (abs(rightPos - servoCenter) < deadzone) rightPos = servoCenter;
  
  leftPos = constrain(leftPos, 0, 180);
  rightPos = constrain(rightPos, 0, 180);
  
  leftServo.write(leftPos);
  rightServo.write(rightPos);
}

// ==================== 纯摇杆控制（全速+方向正确） ====================
void processJoystickInput(const byte* data) {
  int LY = data[7];  // 左摇杆Y → 左舵机
  int RY = data[5];  // 右摇杆Y → 右舵机

  // 左舵机（正常方向）
  int leftPos = map(LY, 0, 255, servoCenter+servoRange, servoCenter-servoRange);
  // 右舵机（方向已修正，无反转）
  int rightPos = map(RY, 0, 255, servoCenter-servoRange, servoCenter+servoRange);
  
  controlServos(leftPos, rightPos);
}

// ==================== 纯按键控制（无方向键） ====================
void processButtonInput(const byte* data) {
  static bool triPressed = false;
  static bool crossPressed = false;
  static bool squPressed = false;
  byte buttons = data[3];

  // 三角键 → 开启继电器
  if (!(buttons & 0x10) && !triPressed) {
    triPressed = true;
    relayState = HIGH;
    digitalWrite(RELAY_PIN, relayState);
  } else if ((buttons & 0x10) && triPressed) triPressed = false;

  // 叉键 → 关闭继电器
  if (!(buttons & 0x40) && !crossPressed) {
    crossPressed = true;
    relayState = LOW;
    digitalWrite(RELAY_PIN, relayState);
  } else if ((buttons & 0x40) && crossPressed) crossPressed = false;

  // 方形键 → 舵机归中
  if (!(buttons & 0x80) && !squPressed) {
    squPressed = true;
    controlServos(servoCenter, servoCenter);
  } else if ((buttons & 0x80) && squPressed) squPressed = false;
}

// ==================== 主循环 ====================
void loop() {
  byte data[9] = {0};
  if (readPS2Data(data)) {
    processJoystickInput(data);
    processButtonInput(data);
  }
  delay(30);
}