#include <Arduino.h>
#include <IRremote.hpp>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

const int buttonPin = 2;

const int frontTrigPin = 4;
const int frontEchoPin = 5;
const int backTrigPin = 6;
const int backEchoPin = 7;

const int irSenderPin = 9;

const int openCommand = 1; // Command to open the bridge
const int closeCommand = 2; // Command to close the bridge

// Define the screen dimensions for the OLED display
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

enum BoatState {
    NO_BOAT,
    APPROACHING_FRONT,
    APPROACHING_BACK,
    PASSING_BACK,
    PASSING_FRONT,
    CLEARED
};

// Variables to track the state of the bridge and the boat
BoatState boatState = NO_BOAT;
bool bridgeIsOpen = false;

enum BridgeMode {
    MANUAL,
    AUTOMATIC
};

// Set the initial bridge mode to AUTOMATIC
BridgeMode bridgeMode = AUTOMATIC;

// Variables to track the last time an object was detected by the ultrasonic sensors
unsigned long lastCheckTimeBack = 0;
unsigned long lastCheckTimeFront = 0;

bool oledReady = false; // Flag to indicate if the OLED display is ready

// put function declarations here:
bool checkButton();

bool checkUltrasonicFront();
bool checkUltrasonicBack();

void updateBridge(bool buttonPressed, bool frontDetected, bool backDetected);

void sendIRCommand(int command);

void oledDisplayStatus();

void setup() {
  // Initialize the button pin with internal pull-up resistor
  pinMode(buttonPin, INPUT_PULLUP);

  // Initialize the ultrasonic sensor pins
  pinMode(frontTrigPin, OUTPUT);
  pinMode(frontEchoPin, INPUT);
  pinMode(backTrigPin, OUTPUT);
  pinMode(backEchoPin, INPUT);

  // Initialize the IR sender
  pinMode(irSenderPin, OUTPUT);
  IrSender.begin(irSenderPin);

  // Initialize the serial communication for debugging
  Serial.begin(9600);
  Wire.begin();

  // Initialize the OLED display
  oledReady = display.begin(SSD1306_SWITCHCAPVCC, 0x3C);

  if (!oledReady) {
    Serial.println(F("SSD1306 initialization failed"));
  } else {
    display.setRotation(1);
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.println(F("Drawbridge Controller"));
    display.display();
  }
}

void loop() {
  // Check the button state and set the detection flags for the ultrasonic sensors
  bool buttonPressed = checkButton();
  bool frontDetected = false;
  bool backDetected = false;
  
  // In AUTOMATIC mode, check the ultrasonic sensors for boat detection
  if (bridgeMode == AUTOMATIC) {
    frontDetected = checkUltrasonicFront();
    delay(50);

    backDetected = checkUltrasonicBack();
    
  }
  // Update the bridge state based on the button and ultrasonic sensor detections
  updateBridge(buttonPressed, frontDetected, backDetected);
  if (oledReady) {
    oledDisplayStatus();
  }
}

// put function definitions here:

bool checkButton() {
    const unsigned long debounceDelay = 50;
    const unsigned long holdDuration = 2000;

    static bool lastReading = HIGH;
    static bool stableState = HIGH;

    static unsigned long debounceTime = 0;
    static unsigned long pressStartTime = 0;

    static bool longPressHandled = false;

    bool reading = digitalRead(buttonPin);

    // Detect a change in the physical button reading
    if (reading != lastReading) {
        lastReading = reading;
        debounceTime = millis();
    }

    // Wait for the reading to stabilize
    if (millis() - debounceTime < debounceDelay) {
        return false;
    }

    // Detect a confirmed button state change
    if (reading != stableState) {
        stableState = reading;

        if (stableState == LOW) {
            pressStartTime = millis();
            longPressHandled = false;
        }
        else {
            // Button was released
            if (!longPressHandled) {
                return true;
            }
        }
    }

    // Check whether the button is being held
    if (stableState == LOW && !longPressHandled) {
        if (millis() - pressStartTime >= holdDuration) {
            bridgeMode = (bridgeMode == MANUAL) ? AUTOMATIC : MANUAL;
            boatState = NO_BOAT;
            lastCheckTimeBack = 0;
            lastCheckTimeFront = 0;

            longPressHandled = true;

            Serial.print("Bridge mode changed to: ");
            Serial.println(bridgeMode == MANUAL ? "MANUAL" : "AUTOMATIC");
        }
    }

    return false;
}

bool checkUltrasonicFront() {
  digitalWrite(frontTrigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(frontTrigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(frontTrigPin, LOW);

  long duration = pulseIn(frontEchoPin, HIGH, 30000); // 30 ms timeout

  if (duration == 0) {
      // No echo received within the timeout period
      lastCheckTimeFront = 0; // Reset the last check time if no echo is received
      return false;
    }

  float distance = duration * 0.0343 / 2; // Convert to centimeters

  bool detected = (distance < 10); // If an object is detected within 10 cm
  if (!detected) {
    lastCheckTimeFront = 0; // Reset the last check time if no object is detected
    return false;
  }

  if (lastCheckTimeFront == 0) {
    lastCheckTimeFront = millis(); // Start the timer when an object is first detected
  } else if (millis() - lastCheckTimeFront >= 500) { // If the object has been detected for more than 500 ms
    // Serial.println("Object detected in front"); // test code
    return true;
  }
  return false;
}

bool checkUltrasonicBack() {
  digitalWrite(backTrigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(backTrigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(backTrigPin, LOW);

  long duration = pulseIn(backEchoPin, HIGH, 30000); // 30 ms timeout

  if (duration == 0) {
      // No echo received within the timeout period
      lastCheckTimeBack = 0; // Reset the last check time if no echo is received
      return false;
    }

  float distance = duration * 0.0343 / 2; // Convert to centimeters

  bool detected = (distance < 10); // If an object is detected within 10 cm
  if (!detected) {
    lastCheckTimeBack = 0; // Reset the last check time if no object is detected
    return false;
  }

  if (lastCheckTimeBack == 0) {
    lastCheckTimeBack = millis(); // Start the timer when an object is first detected
  } else if (millis() - lastCheckTimeBack >= 500) { // If the object has been detected for more than 500 ms
    // Serial.println("Object detected in back"); // test code
    return true;
  }
  return false;
}

void updateBridge(bool buttonPressed, bool frontDetected, bool backDetected) {
  static unsigned long clearTime = 0;
  const unsigned long clearDelay = 2000; // 2 seconds

  if (bridgeMode == MANUAL) {
    clearTime = 0; // Reset the clear timer in manual mode

    if (buttonPressed) {
      bridgeIsOpen = !bridgeIsOpen;
      if (bridgeIsOpen) {
        sendIRCommand(openCommand); // Command to open the bridge
        Serial.println("Bridge opened via button press");
      } else {
        sendIRCommand(closeCommand); // Command to close the bridge
        Serial.println("Bridge closed via button press");
      }
    }
    return; // Exit the function to avoid processing boat detection in manual mode
  }

  if (bridgeMode == AUTOMATIC) {
    if (boatState == NO_BOAT)
  {

      if (frontDetected)
      {
        boatState = APPROACHING_FRONT;
        Serial.println("Boat approaching from front");
        bridgeIsOpen = true;
        sendIRCommand(openCommand); // Command to open the bridge
      }
      else if (backDetected)
      {
        boatState = APPROACHING_BACK;
        Serial.println("Boat approaching from back");
        bridgeIsOpen = true;
        sendIRCommand(openCommand); // Command to open the bridge
      }
    }
    else if (boatState == APPROACHING_FRONT)
    {
      if (!frontDetected)
      {
        boatState = PASSING_FRONT;
        Serial.println("Boat passing from front");
      }
    }
    else if (boatState == APPROACHING_BACK)
    {
      if (!backDetected)
      {
        boatState = PASSING_BACK;
        Serial.println("Boat passing from back");
      }
    }
    else if (boatState == PASSING_FRONT)
    {
      if (backDetected)
      {
        boatState = CLEARED;
        Serial.println("Boat cleared from front");
      }
    }
    else if (boatState == PASSING_BACK)
    {
      if (frontDetected)
      {
        boatState = CLEARED;
        Serial.println("Boat cleared from back");
      }
    }
    else if (boatState == CLEARED)
    {
      if (frontDetected || backDetected)
      {
        clearTime = 0; // Reset the clear timer if a boat is detected again
      }
      else if (clearTime == 0)
      {
        clearTime = millis(); // Start the clear timer
      }
      else if (millis() - clearTime >= clearDelay)
      {
        Serial.println("Boat cleared the area, closing bridge");
        bridgeIsOpen = false;
        clearTime = 0; // Reset the clear timer
        sendIRCommand(closeCommand); // Command to close the bridge
        boatState = NO_BOAT;
      }
    }
  }
}

void sendIRCommand(int command) {
    IrSender.sendNEC(0x00, command, 0); // Send the command with 0 repeats
    Serial.print("Sent IR command: ");
    Serial.println(command);
}

void oledDisplayStatus() {
    display.clearDisplay();
    display.setCursor(0, 0);
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    // Display the bridge mode
    display.print("Mode: ");
    if (bridgeMode == MANUAL) {
        display.println("MANUAL");
    } else {
        display.println("AUTOMATIC");
    }

    // Display the bridge state
    display.print("Bridge: ");
    if (bridgeIsOpen) {
        display.println("OPEN");
    } else {
        display.println("CLOSED");
    }

    // Display the boat state
    display.print("Boat: ");
    switch (boatState) {
        case NO_BOAT:
            display.println("NO BOAT");
            break;
        case APPROACHING_FRONT:
            display.println("APPROACHING FRONT");
            break;
        case APPROACHING_BACK:
            display.println("APPROACHING BACK");
            break;
        case PASSING_FRONT:
            display.println("PASSING FRONT");
            break;
        case PASSING_BACK:
            display.println("PASSING BACK");
            break;
        case CLEARED:
            display.println("CLEARED");
            break;
    }

    // Update the OLED display
    display.display();
}

