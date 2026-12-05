// Pinscan: tra chân cổng Grove A (analog) và D (relay) trên YoloUNO.
// Cách dùng (Serial 115200):
//   - Tự in mỗi 1 s: analogRead của các chân ứng viên. Cắm cảm biến đất/ánh sáng
//     vào từng cổng vàng, xem chân nào đổi giá trị khi chạm/che.
//   - Gõ "h<pin>" (ví dụ h6) để đưa chân lên HIGH, "l6" để xuống LOW:
//     cắm relay vào cổng trắng, thử lần lượt đến khi relay kêu tách.
//   - Gõ "s" để dừng/tiếp tục in analog.
// Đã loại: 0 (BOOT), 11/12 (I2C), 19/20 (USB), 26-37 (flash/PSRAM), 43/44 (UART), 45/46/48 (NeoPixel/LED/strap).
#include <Arduino.h>

static const uint8_t PINS[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 13, 14, 15, 16, 17, 18, 21, 38, 39, 40, 41, 42, 47};
static bool printing = true;
static bool driven[64] = {false};  // chan da dat h/l: khong doc analog nua de khong bi tra ve INPUT

void setup()
{
    Serial.begin(115200);
    delay(1500);
    analogReadResolution(12);
    Serial.println("PINSCAN ready. h<pin>/l<pin> = set pin, s = toggle analog print");
}

void loop()
{
    while (Serial.available())
    {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();
        if (cmd == "a")
        {
            // Quet tu dong: moi chan HIGH 3 s roi LOW. Bo 19/20 (USB), 11/12 (I2C), 1-4 (cam bien).
            static const uint8_t OUT_PINS[] = {5, 6, 7, 8, 9, 10, 13, 14, 15, 16, 17, 18, 21, 38, 39, 40, 41, 42, 47};
            printing = false;
            for (uint8_t p : OUT_PINS)
            {
                driven[p] = true;
                pinMode(p, OUTPUT);
                Serial.printf(">>> dang bat GPIO%d\n", p);
                digitalWrite(p, HIGH);
                delay(3000);
                digitalWrite(p, LOW);
                delay(700);
            }
            Serial.println("Quet xong.");
        }
        else if (cmd == "s")
        {
            printing = !printing;
            Serial.println(printing ? "print ON" : "print OFF");
        }
        else if (cmd.length() >= 2 && (cmd[0] == 'h' || cmd[0] == 'l'))
        {
            int pin = cmd.substring(1).toInt();
            if (pin < 0 || pin >= 64)
                continue;
            driven[pin] = true;
            pinMode(pin, OUTPUT);
            digitalWrite(pin, cmd[0] == 'h' ? HIGH : LOW);
            Serial.printf("GPIO%d = %s\n", pin, cmd[0] == 'h' ? "HIGH" : "LOW");
        }
    }
    if (printing)
    {
        for (uint8_t p : PINS)
        {
            if (driven[p])
                continue;
            pinMode(p, INPUT);
            Serial.printf("%d:%d ", p, analogRead(p));
        }
        Serial.println();
    }
    delay(1000);
}
