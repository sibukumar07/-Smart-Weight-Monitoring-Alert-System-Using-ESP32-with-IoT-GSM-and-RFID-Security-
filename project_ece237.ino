#include <SPI.h>
#include <MFRC522.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

// RFID pins
#define RST_PIN 22
#define SS_PIN 21
MFRC522 rfid(SS_PIN, RST_PIN);

// Wi-Fi credentials
const char* ssid = "gautam@07";
const char* password = "1234567890";


// Web server
WebServer server(80);

// Structure to store student data
struct StudentData {
  String name;
  String uid;
  time_t timeIn;
  time_t timeOut;
  String attendance;
  unsigned long lastRead; // To prevent duplicate reads
};

// Data storage
std::vector<StudentData> records;

// Helper: Get current Indian time as UNIX timestamp
time_t getIndianTime() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    Serial.println("Failed to obtain time");
    return 0;
  }
  return mktime(&timeinfo);
}

// Helper: Convert time_t to String
String formatTime(time_t t) {
  if (t == 0) return "N/A";
  struct tm* timeInfo = localtime(&t);
  char buffer[20];
  strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", timeInfo);
  return String(buffer);
}

// Helper: Read name from block 4 of RFID card
String readNameFromRFID() {
  byte buffer[18];
  byte size = sizeof(buffer);
  String name = "";

  if (rfid.MIFARE_Read(4, buffer, &size) == MFRC522::STATUS_OK) {
    for (byte i = 0; i < 16; i++) {
      if (buffer[i] != 0) {
        name += (char)buffer[i];
      }
    }
    name.trim(); // Correctly trim whitespace
  } else {
    name = "Unknown";
  }
  return name;
}

// Add or update student records
void processRFID(String uid, String name) {
  time_t currentTime = getIndianTime();
  unsigned long currentMillis = millis();
  bool recordFound = false;

  // Prevent duplicate reads for the same UID within 2 seconds
  for (auto& record : records) {
    if (record.uid == uid && (currentMillis - record.lastRead < 2000)) {
      return;
    }
  }

  for (auto& record : records) {
    if (record.uid == uid && record.timeOut == 0) {
      // Update time-out
      record.timeOut = currentTime;

      // Calculate attendance
      double timeDifference = difftime(record.timeOut, record.timeIn);
      if (timeDifference > 30) {
        record.attendance = "Present";
      } else {
        record.attendance = "Absent";
      }

      record.lastRead = currentMillis;
      recordFound = true;
      break;
    }
  }

  if (!recordFound) {
    // Add a new record
    StudentData newRecord = {name, uid, currentTime, 0, "", currentMillis};
    records.push_back(newRecord);
  }
}

// Serve the dynamic webpage
void handleRoot() {
  String html = "<html><head><meta http-equiv='refresh' content='2'><style>";
  html += "table {width: 100%; border-collapse: collapse;}";
  html += "th, td {border: 1px solid black; padding: 8px; text-align: center;}";
  html += ".green {background-color: lightgreen;}";
  html += ".red {background-color: lightcoral;}";
  html += "</style></head><body>";
  html += "<h1>RFID Attendance System</h1>";
  html += "<table><tr><th>Name</th><th>UID</th><th>Time-In</th><th>Time-Out</th><th>Attendance</th></tr>";

  for (const auto& record : records) {
    html += "<tr>";
    html += "<td>" + record.name + "</td>";
    html += "<td>" + record.uid + "</td>";
    html += "<td>" + formatTime(record.timeIn) + "</td>";
    html += "<td>" + formatTime(record.timeOut) + "</td>";
    String attendanceClass = (record.attendance == "Present") ? "green" : "red";
    html += "<td class='" + attendanceClass + "'>" + record.attendance + "</td>";
    html += "</tr>";
  }

  html += "</table></body></html>";
  server.send(200, "text/html", html);
}

// Read RFID and process the data
void readRFID() {
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) {
    return;
  }

  // Get UID
  String uid = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    uid += String(rfid.uid.uidByte[i], HEX);
  }

  // Read name from block 4
  String name = readNameFromRFID();

  // Log to Serial Monitor
  Serial.println("UID: " + uid);
  Serial.println("Name: " + name);

  // Process the data
  processRFID(uid, name);

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}

void setup() {
  Serial.begin(115200);

  // Connect to Wi-Fi
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Connecting to WiFi...");
  }
  Serial.println("Connected to WiFi");
  Serial.println("IP Address: " + WiFi.localIP().toString());

  // Start web server
  server.on("/", handleRoot);
  server.begin();

  // Initialize RFID
  SPI.begin();
  rfid.PCD_Init();

  // Set up Indian timezone
  configTime(5 * 3600 + 30 * 60, 0, "pool.ntp.org");
}

void loop() {
  readRFID();
  server.handleClient();
}
