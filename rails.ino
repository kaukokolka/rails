#include <math.h>
#include <LCD_I2C.h>
#include <Servo.h>
#include <Encoder.h>

LCD_I2C lcd(0x27, 16, 2);
Servo myServo;
Encoder myEnc(2, 3);

//Pins
const int motorPin1 = 5;
const int motorPin2 = 6;
const int servoPin = 9;
const int buttonDownPin = 8;
const int buttonUpPin = 7;
const int encButtonPin = 4;
const int sensor1Pin = A0; // Analog input pin for the sensor
const int sensor2Pin = A1; // Analog input pin for the sensor

//servo
bool servoUp = false; //Stores whether servo is turned 180
const int servoPosUp = 35;
const int servoPosDown = 140;

//encoder
long encOldPos = -999;
long encNewPos = 0;
const int encPosMax = 40;

//lever
bool pressedUp = false; //Stores whether lever has been pressed upwards

//sensor
unsigned long lastSensorRead = 0;
unsigned long lastSensor1Detection = 0;
const int sensorReadInterval = 100; // Time interval for sensor readings (ms)
float distanceBetweenSensors = 11.0; // Distance in cm between sensors
bool calcSpeed = false;            // Tracks if speed calculation is active
bool wasOnTheOthaOne = false;      // Tracks if bogie passed the 2nd sensor(warns 1st sensor not to calcSpeed)


//dc motor (rail)
const int motorUpdateInterval = 50; // Time interval for checking if motor should start running (ms)
unsigned long lastMotorUpdate = 0; // Tracks last motor update time
bool motorActive = true;          // Tracks if the motor cycle is active
bool increasing = true;            // Whether motor speed is increasing or decreasing

void setup(){
  Serial.begin(9600);
  //Set pins as outputs
  pinMode(motorPin1, OUTPUT);
  pinMode(motorPin2, OUTPUT);
  pinMode(buttonDownPin, INPUT_PULLUP);
  pinMode(buttonUpPin, INPUT_PULLUP);
  pinMode(encButtonPin, INPUT_PULLUP);

  lcd.begin();
  lcd.backlight();
  delay(500);
  lcd.print("Laipni Lugti"); // You can make spaces using well... spaces
  lcd.setCursor(0, 1); // Or setting the cursor in the desired position.
  lcd.print("Stacija");
  delay(500);

  myServo.attach(servoPin);
  myServo.write(servoPosDown);
  delay(500);

  myEnc.write(0);
}


void loop(){
  unsigned long currentTime = millis();
  sensorCheck(currentTime);
  checkLever();
  checkEnc();
}

bool sensor1Triggered = false;
bool sensor2Triggered = false;

void sensorCheck(unsigned long currentTime) {
  // Task 3: Read IR Sensors
  if (currentTime - lastSensorRead >= sensorReadInterval) {
    lastSensorRead = currentTime;

    // **Sensor 1 on A0**
    int sensorValue = analogRead(sensor1Pin); // Read sensor 1 value
    Serial.print("1: ");
    Serial.println(sensorValue);


    if (sensorValue <= 800 && !sensor1Triggered) { // Trigger only if not already triggered
      Serial.println("1: Object detected");
      if (!wasOnTheOthaOne && !sensor1Triggered) { // If Sensor 2 wasn't triggered first and 1st time sensor 1 triggers
        sensor1Triggered = true;  // Mark as triggered
        calcSpeed = true;      // Enable speed calculation
        lastSensor1Detection = currentTime; // Store time for speed calculation
      } else {
        wasOnTheOthaOne = false; // Reset state if Sensor 2 was triggered first
      }
    }

    if (sensorValue > 800) { // Reset trigger when object moves away
      sensor1Triggered = false;
    }

    // **Sensor 2 on A1**
    int sensorValue2 = analogRead(sensor2Pin); // Read sensor 2 value
    Serial.print("2: ");
    Serial.println(sensorValue2);

    if (sensorValue2 <= 800 && !sensor2Triggered) { // Trigger only if not already triggered
      sensor2Triggered = true;  // Mark as triggered
      Serial.println("2: Object detected");

      if (calcSpeed) { // If Sensor 1 was triggered first → Calculate speed
        float timeTaken = (currentTime - lastSensor1Detection) / 1000.0; // Convert to seconds
        float measuredSpeed = distanceBetweenSensors / timeTaken; // Speed in cm/s
        int roundedSpeed = ceil(measuredSpeed);

        Serial.print("Speed: ");
        Serial.print(roundedSpeed);
        Serial.println(" cm/s");

        lcd.setCursor(0, 0);
        lcd.print("Speed:          ");
        lcd.setCursor(7, 0);
        lcd.print(roundedSpeed);
        lcd.print(" cm/s");


        calcSpeed = false; // Reset speed calculation state
      } else {
        wasOnTheOthaOne = true; // Mark that Sensor 2 was triggered first
      }
    }

    if (sensorValue2 > 500) { // Reset trigger when object moves away
      sensor2Triggered = false;
    }
  }
}

bool turnState = false;

void servo() {  //checks servo status, moves if lever status differs from servo's
  if (!pressedUp && servoUp) {
    servoUp = false;
    myServo.write(servoPosDown);
    Serial.println("lever moved down > servo responds");
  } else if (pressedUp && !servoUp) { 
    servoUp = true;
    myServo.write(servoPosUp);
    Serial.println("lever moved up > servo responds");
  }
}

void checkLever() { //checks lever status
  if (digitalRead(buttonDownPin) == LOW && pressedUp) { //lever pushed down
    pressedUp = false;
    servo();
    Serial.println("lever moved down");
  } else if (digitalRead(buttonUpPin) == LOW && !pressedUp) { //lever pushed up
    pressedUp = true;
    servo();
    Serial.println("lever moved up");
  }
}

void checkEnc() { //checks encoder value and sends to dc motor
  encNewPos = myEnc.read();
  if (digitalRead(encButtonPin) == LOW) {
    myEnc.write(0);      // Reset encoder position in software
    encNewPos = 0;       // Reset speed tracking
    encOldPos = 0;       // Keep everything in sync
    motor('f', 0);       // Stop the motor
    printSpeedLCD('f', 0); // Update LCD to show speed = 0
    Serial.println("Encoder reset to 0!");
    return;  // Exit the function to prevent further execution
  }
  if (encNewPos != encOldPos) {
    if(encNewPos <= encPosMax && encNewPos >= -encPosMax) {
      encOldPos = encNewPos;
    } else if (encNewPos > encPosMax) {
      myEnc.write(encPosMax); // Reset to max limit
      encNewPos = encPosMax;
    } else if (encNewPos < -encPosMax) {
      myEnc.write(-encPosMax); // Reset to min limit
      encNewPos = -encPosMax;
    }
    Serial.print("Enc now sending ");
    Serial.println(encNewPos);
    int motorSpeed = map(abs(encNewPos), 0, encPosMax, 0, 255);
    char direction = (encNewPos > 0) ? 'b' : 'f';
    motor(direction, motorSpeed);
    printSpeedLCD(direction, motorSpeed);
  }
}

void printSpeedLCD(char direction, int speed) {
  lcd.setCursor(0, 1);
  if (direction == 'f') {
    lcd.print("Throttle: +   ");
    lcd.setCursor(11, 1);
    lcd.print(speed);
  } else if (direction == 'b') {
    lcd.print("Throttle: -   ");
    lcd.setCursor(11, 1);
    lcd.print(speed);
  }
}

void motor(char direction, int speed) {
  speed = constrain(speed, 0, 255); // Ensure valid range
  Serial.print(direction);
  Serial.print(" ");
  Serial.println(speed);
  if (direction == 'f') { // Forwards
    analogWrite(motorPin1, speed);    // Set PWM speed on B1A
    digitalWrite(motorPin2, 0);        // Ensure B1B is LOW
    Serial.println(speed);
  } else if (direction == 'b') { // Backwards
    digitalWrite(motorPin1, 0);        // Ensure B1A is LOW
    analogWrite(motorPin2, speed);    // Set PWM speed on B1B
    Serial.println(speed);
  } else { // Stop
    digitalWrite(motorPin1, 0);
    digitalWrite(motorPin2, 0);
    Serial.println(speed);
  }
}