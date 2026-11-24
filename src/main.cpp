#include <Arduino.h>
#include <IRremote.hpp>

const int buttonPin = 2;

const int frontTrigPin = 4;
const int frontEchoPin = 5;
const int backTrigPin = 6;
const int backEchoPin = 7;

const int irSenderPin = 9;

const int openCommand = 1; // Command to open the bridge
const int closeCommand = 2; // Command to close the bridge

enum BoatState {
    NO_BOAT,
    APPROACHING_FRONT,
    APPROACHING_BACK,
    PASSING_BACK,
    PASSING_FRONT,
    CLEARED
};

BoatState boatState = NO_BOAT;
bool bridgeIsOpen = false;

enum BridgeMode {
    MANUAL,
    AUTOMATIC
};

BridgeMode bridgeMode = AUTOMATIC;

unsigned long lastCheckTimeBack = 0;
unsigned long lastCheckTimeFront = 0;

// put function declarations here:

bool checkButton();
bool checkUltrasonicFront();
bool checkUltrasonicBack();
void updateBridge(bool buttonPressed, bool frontDetected, bool backDetected);
void sendIRCommand(int command);

void setup() {
  pinMode(buttonPin, INPUT_PULLUP);

  pinMode(frontTrigPin, OUTPUT);
  pinMode(frontEchoPin, INPUT);
  pinMode(backTrigPin, OUTPUT);
  pinMode(backEchoPin, INPUT);

  pinMode(irSenderPin, OUTPUT);

  IrSender.begin(irSenderPin);

  Serial.begin(9600);
}

void loop() {
  bool buttonPressed = checkButton();
  bool frontDetected = false;
  bool backDetected = false;
  
  if (bridgeMode == AUTOMATIC) {
    frontDetected = checkUltrasonicFront();
    delay(50);

    backDetected = checkUltrasonicBack();
    
  }

  updateBridge(buttonPressed, frontDetected, backDetected);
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