// CAN Bus Test Rig - ESP32-S3 with MCP2515
// Set this flag to choose mode for each board
#define IS_SENDER false  // true = sender, false = receiver

#include <SPI.h>
#include <mcp2515.h>

// MCP2515 SPI pins for ESP32-S3
#define CAN_CS    5    // Chip Select
#define CAN_INT   4    // Interrupt (optional but recommended)
#define SPI_MOSI  11
#define SPI_MISO  19
#define SPI_SCK   18

MCP2515 mcp2515(CAN_CS);

// Test data structure
struct TestData {
  uint32_t counter;
  float temperature;
  uint16_t rpm;
  uint8_t gear;
} testData;

unsigned long lastSendTime = 0;
const unsigned long SEND_INTERVAL = 100; // Send every 100ms (10Hz)

void setup() {
  Serial.begin(115200);
  delay(1000);
  
  #if IS_SENDER
    Serial.println("=== CAN BUS SENDER ===");
  #else
    Serial.println("=== CAN BUS RECEIVER ===");
  #endif
  
  // Initialize SPI with custom pins
  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI, CAN_CS);
  
  // Initialize MCP2515
  mcp2515.reset();
  mcp2515.setBitrate(CAN_500KBPS, MCP_8MHZ); // Adjust MCP_8MHZ to your crystal freq
  mcp2515.setNormalMode();
  
  Serial.println("MCP2515 Initialized");
  Serial.println("CAN Bitrate: 500kbps");
  
  #if IS_SENDER
    // Initialize test data
    testData.counter = 0;
    testData.temperature = 20.5;
    testData.rpm = 1000;
    testData.gear = 1;
    Serial.println("Ready to send test data...");
  #else
    Serial.println("Listening for CAN messages...");
  #endif
  
  Serial.println("---");
}

void loop() {
  #if IS_SENDER
    senderLoop();
  #else
    receiverLoop();
  #endif
}

void senderLoop() {
  if (millis() - lastSendTime >= SEND_INTERVAL) {
    lastSendTime = millis();
    
    // Update test data
    testData.counter++;
    testData.temperature += 0.1;
    testData.rpm = 1000 + (testData.counter % 6000);
    testData.gear = 1 + (testData.counter % 6);
    
    // Send multiple CAN messages with different IDs
    
    // Message 1: Counter and Gear (ID 0x100)
    struct can_frame frame1;
    frame1.can_id = 0x100;
    frame1.can_dlc = 8;
    frame1.data[0] = (testData.counter >> 24) & 0xFF;
    frame1.data[1] = (testData.counter >> 16) & 0xFF;
    frame1.data[2] = (testData.counter >> 8) & 0xFF;
    frame1.data[3] = testData.counter & 0xFF;
    frame1.data[4] = testData.gear;
    frame1.data[5] = 0x00;
    frame1.data[6] = 0x00;
    frame1.data[7] = 0x00;
    
    // Message 2: Temperature (ID 0x200)
    struct can_frame frame2;
    frame2.can_id = 0x200;
    frame2.can_dlc = 4;
    uint32_t tempInt = *((uint32_t*)&testData.temperature);
    frame2.data[0] = (tempInt >> 24) & 0xFF;
    frame2.data[1] = (tempInt >> 16) & 0xFF;
    frame2.data[2] = (tempInt >> 8) & 0xFF;
    frame2.data[3] = tempInt & 0xFF;
    
    // Message 3: RPM (ID 0x300)
    struct can_frame frame3;
    frame3.can_id = 0x300;
    frame3.can_dlc = 2;
    frame3.data[0] = (testData.rpm >> 8) & 0xFF;
    frame3.data[1] = testData.rpm & 0xFF;
    
    // Send all frames
    MCP2515::ERROR result1 = mcp2515.sendMessage(&frame1);
    MCP2515::ERROR result2 = mcp2515.sendMessage(&frame2);
    MCP2515::ERROR result3 = mcp2515.sendMessage(&frame3);
    
    // Print status
    Serial.printf("Sent #%lu | Gear:%d | Temp:%.1f°C | RPM:%d | Status: %s %s %s\n",
                  testData.counter,
                  testData.gear,
                  testData.temperature,
                  testData.rpm,
                  (result1 == MCP2515::ERROR_OK) ? "✓" : "✗",
                  (result2 == MCP2515::ERROR_OK) ? "✓" : "✗",
                  (result3 == MCP2515::ERROR_OK) ? "✓" : "✗");
  }
}

void receiverLoop() {
  struct can_frame frame;
  
  if (mcp2515.readMessage(&frame) == MCP2515::ERROR_OK) {
    // Print received message
    Serial.printf("ID: 0x%03X | DLC: %d | Data: ", frame.can_id, frame.can_dlc);
    
    for (int i = 0; i < frame.can_dlc; i++) {
      Serial.printf("%02X ", frame.data[i]);
    }
    Serial.print("| ");
    
    // Decode specific messages
    switch (frame.can_id) {
      case 0x100: {
        uint32_t counter = ((uint32_t)frame.data[0] << 24) |
                          ((uint32_t)frame.data[1] << 16) |
                          ((uint32_t)frame.data[2] << 8) |
                          frame.data[3];
        uint8_t gear = frame.data[4];
        Serial.printf("Counter: %lu, Gear: %d", counter, gear);
        break;
      }
      case 0x200: {
        uint32_t tempInt = ((uint32_t)frame.data[0] << 24) |
                          ((uint32_t)frame.data[1] << 16) |
                          ((uint32_t)frame.data[2] << 8) |
                          frame.data[3];
        float temp = *((float*)&tempInt);
        Serial.printf("Temperature: %.1f°C", temp);
        break;
      }
      case 0x300: {
        uint16_t rpm = ((uint16_t)frame.data[0] << 8) | frame.data[1];
        Serial.printf("RPM: %d", rpm);
        break;
      }
      default:
        Serial.print("Unknown ID");
        break;
    }
    
    Serial.println();
  }
}
