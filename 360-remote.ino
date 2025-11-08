/*
    Insta360 BLE Remote for ESP32-S3
    Connects to Insta360 camera (X3, X5, etc.) via BLE and sends commands
*/

#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEClient.h>

// Insta360 BLE Service and Characteristics
static BLEUUID serviceUUID("0000be80-0000-1000-8000-00805f9b34fb");
static BLEUUID writeCharUUID("0000be81-0000-1000-8000-00805f9b34fb");
static BLEUUID readCharUUID("0000be82-0000-1000-8000-00805f9b34fb");

BLEClient* pClient = nullptr;
BLERemoteCharacteristic* pWriteCharacteristic = nullptr;
BLERemoteCharacteristic* pReadCharacteristic = nullptr;
BLEAdvertisedDevice* myDevice = nullptr;
bool deviceConnected = false;
bool doConnect = false;
bool doScan = false;

// Message counter (starts at 0x0200 = 512)
uint16_t messageCounter = 0x0200;

// Button configuration
#define BUTTON_PIN 12
bool lastButtonState = HIGH;
bool isRecording = false;
unsigned long lastDebounceTime = 0;
unsigned long lastCommandTime = 0;
const unsigned long debounceDelay = 50;  // 50ms debounce
const unsigned long commandDelay = 500;  // 500ms minimum between commands (reduced for testing)
bool buttonEnabled = false;  // Disable button for testing - set to true to re-enable

// Callback for notifications from camera
class MyClientCallbacks : public BLEClientCallbacks {
  void onConnect(BLEClient* pclient) {
    Serial.println("Connected to Insta360 camera");
    deviceConnected = true;
  }

  void onDisconnect(BLEClient* pclient) {
    Serial.println("Disconnected from Insta360 camera");
    deviceConnected = false;
    doScan = true;
  }
};

// Scan for Insta360 camera
class MyAdvertisedDeviceCallbacks: public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice advertisedDevice) {
    Serial.print("BLE Advertised Device found: ");
    Serial.println(advertisedDevice.toString().c_str());

    // Check if device is advertising the Insta360 service UUID
    if (advertisedDevice.haveServiceUUID() &&
        advertisedDevice.isAdvertisingService(serviceUUID)) {
      Serial.println("Found Insta360 camera!");
      BLEDevice::getScan()->stop();
      myDevice = new BLEAdvertisedDevice(advertisedDevice);
      doConnect = true;
      doScan = false;
    }
  }
};

// Send command to camera (splits into 20-byte chunks)
void sendCommand(uint8_t* data, size_t length) {
  if (!deviceConnected || pWriteCharacteristic == nullptr) {
    Serial.println("Not connected to camera!");
    return;
  }

  Serial.print("Sending command (");
  Serial.print(length);
  Serial.println(" bytes):");
  for (size_t i = 0; i < length; i++) {
    Serial.printf("%02X ", data[i]);
  }
  Serial.println();

  // Split into 20-byte chunks
  size_t offset = 0;
  while (offset < length) {
    size_t chunkSize = (length - offset > 20) ? 20 : (length - offset);
    pWriteCharacteristic->writeValue(data + offset, chunkSize, false);
    offset += chunkSize;
    delay(10);  // Small delay between chunks
  }
}

// Generic command builder for Mode 0x04 commands
// Command structure: length(1) + 000000(3) + mode(1) + 0000(2) +
//                    cmd(1) + 00(1) + counter(2) + 0000(2) + 800000(3)
// Example: 10 000000 04 0000 03 00 020C 0000 800000
void sendMode04Command(uint8_t command) {
  uint8_t cmd[16] = {
    0x10,                    // Length (16 bytes including length byte)
    0x00, 0x00, 0x00,        // Padding (3 bytes)
    0x04,                    // Mode 0x04
    0x00, 0x00,              // Padding (2 bytes)
    command,                 // Command byte
    0x00,                    // Padding (1 byte)
    0x02, 0x01,              // Message counter (little endian, will be updated)
    0x00, 0x00,              // Padding (2 bytes)
    0x80, 0x00, 0x00         // Footer (3 bytes)
  };

  // Update message counter (starts at 0x0200 = 512, increments)
  messageCounter++;
  cmd[9] = (messageCounter >> 8) & 0xFF;
  cmd[10] = messageCounter & 0xFF;

  sendCommand(cmd, sizeof(cmd));
}

// App mode commands
void enterAppMode() {
  Serial.println("Entering app mode...");
  sendMode04Command(0x01);
}

void exitAppMode() {
  Serial.println("Exiting app mode...");
  sendMode04Command(0x02);
}

// Shutter/Record commands (work in current camera mode)
void takePhoto() {
  Serial.println("Taking photo (works in photo mode only)...");
  sendMode04Command(0x03);
}

void startRecording() {
  Serial.println("Starting recording (press record button in current mode)...");
  // Send the command for the current mode
  // 0x04 for normal video, 0x29 for bullet time, 0x33 for HDR,
  // 0x3D for timeshift, 0x45 for loop recording
  // For simplicity, we'll use 0x04 (works for standard video mode)
  sendMode04Command(0x04);
}

void stopRecording() {
  Serial.println("Stopping recording (universal stop)...");
  sendMode04Command(0x05);  // 0x05 stops recording in any video mode
}

// System commands
void rebootCamera() {
  Serial.println("Rebooting camera...");
  sendMode04Command(0x20);
}

void setup() {
  Serial.begin(115200);
  Serial.println("Insta360 BLE Remote Starting...");

  // Setup button pin with internal pull-up
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  Serial.println("Button configured on pin 12 (ground to start/stop recording)");

  BLEDevice::init("");

  // Start scanning for Insta360 camera
  BLEScan* pBLEScan = BLEDevice::getScan();
  pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
  pBLEScan->setInterval(1349);
  pBLEScan->setWindow(449);
  pBLEScan->setActiveScan(true);
  pBLEScan->start(5, false);

  Serial.println("Scanning for Insta360 camera (service UUID: 0000be80-...)...");
  Serial.println("Make sure your camera is powered on and in range.");
}

bool connectToServer() {
  Serial.print("Forming a connection to ");
  Serial.println(myDevice->getAddress().toString().c_str());

  pClient = BLEDevice::createClient();
  Serial.println(" - Created client");

  pClient->setClientCallbacks(new MyClientCallbacks());

  // Connect to the remote BLE Server
  if (!pClient->connect(myDevice)) {
    Serial.println(" - Connection failed!");
    return false;
  }
  Serial.println(" - Connected to server");

  // Give connection time to stabilize
  delay(500);

  // Obtain a reference to the service we are after in the remote BLE server
  Serial.println(" - Getting service...");
  BLERemoteService* pRemoteService = pClient->getService(serviceUUID);
  if (pRemoteService == nullptr) {
    Serial.print("Failed to find our service UUID: ");
    Serial.println(serviceUUID.toString().c_str());
    pClient->disconnect();
    return false;
  }
  Serial.println(" - Found our service");

  // Get write characteristic
  Serial.println(" - Getting write characteristic...");
  pWriteCharacteristic = pRemoteService->getCharacteristic(writeCharUUID);
  if (pWriteCharacteristic == nullptr) {
    Serial.print("Failed to find write characteristic UUID: ");
    Serial.println(writeCharUUID.toString().c_str());
    pClient->disconnect();
    return false;
  }
  Serial.println(" - Found write characteristic");

  // Get read characteristic and enable notifications
  Serial.println(" - Getting read characteristic...");
  pReadCharacteristic = pRemoteService->getCharacteristic(readCharUUID);
  if (pReadCharacteristic != nullptr) {
    Serial.println(" - Found read characteristic");
    if (pReadCharacteristic->canNotify()) {
      Serial.println(" - Registering for notifications...");
      pReadCharacteristic->registerForNotify(
          [](BLERemoteCharacteristic* pBLERemoteCharacteristic,
             uint8_t* pData, size_t length, bool isNotify) {
        Serial.print("Notification from camera: ");
        for (size_t i = 0; i < length; i++) {
          Serial.printf("%02X ", pData[i]);
        }
        Serial.println();
      });
      Serial.println(" - Registered for notifications");
    } else {
      Serial.println(" - Characteristic does not support notifications");
    }
  } else {
    Serial.println(" - Read characteristic not found (optional)");
  }

  deviceConnected = true;
  Serial.println(" - Connection setup complete!");

  // Enter app mode to enable camera control
  delay(500);
  Serial.println(" - Entering app mode...");
  enterAppMode();
  delay(500);

  return true;
}

void loop() {
  // Handle connection
  if (doConnect == true) {
    if (connectToServer()) {
      Serial.println("\n=== Insta360 Remote Ready ===");
      Serial.println("IMPORTANT: Commands trigger actions in the CURRENT camera mode.");
      Serial.println("Change modes manually on the camera before using these commands.\n");
      Serial.println("Serial Commands:");
      Serial.println("  's' or 'S' - Start recording (in current video mode)");
      Serial.println("  't' or 'T' - Stop recording (works in any mode)");
      Serial.println("  'p' or 'P' - Take photo (only works in photo mode)");
      Serial.println("  'a' or 'A' - Enter app mode");
      Serial.println("  'e' or 'E' - Exit app mode");
      Serial.println("  'r' or 'R' - Reboot camera");
      Serial.println("=============================\n");
    } else {
      Serial.println("We have failed to connect to the server.");
    }
    doConnect = false;
  }

  // Handle disconnection - restart scan
  if (doScan && !deviceConnected) {
    BLEDevice::getScan()->start(0);
    doScan = false;
  }

  // Handle button press (with debouncing and command rate limiting)
  if (deviceConnected && buttonEnabled) {
    bool buttonState = digitalRead(BUTTON_PIN);
    unsigned long currentTime = millis();

    // Check if button state changed
    if (buttonState != lastButtonState) {
      lastDebounceTime = currentTime;
    }

    // If enough time has passed since last state change AND last command
    if ((currentTime - lastDebounceTime) > debounceDelay &&
        (currentTime - lastCommandTime) > commandDelay) {
      // Button is pressed (LOW) and not recording
      if (buttonState == LOW && !isRecording) {
        Serial.println("Button pressed - Starting recording...");
        startRecording();
        isRecording = true;
        lastCommandTime = currentTime;
      } else if (buttonState == HIGH && isRecording) {
        // Button is released (HIGH) and currently recording
        Serial.println("Button released - Stopping recording...");
        stopRecording();
        isRecording = false;
        lastCommandTime = currentTime;
      }
    }

    lastButtonState = buttonState;
  }

  // Handle serial commands (with rate limiting)
  if (Serial.available() > 0 && deviceConnected) {
    unsigned long currentTime = millis();
    char cmd = Serial.read();

    // Rate limit serial commands too
    if ((currentTime - lastCommandTime) < commandDelay) {
      Serial.print("Command ignored - too soon (wait ");
      Serial.print(commandDelay / 1000.0);
      Serial.println(" sec)");
      return;
    }

    if (cmd == 's' || cmd == 'S') {
      startRecording();
      isRecording = true;
      lastCommandTime = currentTime;
    } else if (cmd == 't' || cmd == 'T') {
      stopRecording();
      isRecording = false;
      lastCommandTime = currentTime;
    } else if (cmd == 'p' || cmd == 'P') {
      takePhoto();
      lastCommandTime = currentTime;
    } else if (cmd == 'a' || cmd == 'A') {
      enterAppMode();
      lastCommandTime = currentTime;
    } else if (cmd == 'e' || cmd == 'E') {
      exitAppMode();
      lastCommandTime = currentTime;
    } else if (cmd == 'r' || cmd == 'R') {
      rebootCamera();
      lastCommandTime = currentTime;
    }
  }

  delay(10);
}
