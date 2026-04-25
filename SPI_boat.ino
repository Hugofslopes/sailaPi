#include <SPI.h>

volatile bool newData = false;
volatile char buffer[50];
volatile byte idx = 0;   // renamed from index

void setup() {
  Serial.begin(9600);

  pinMode(MISO, OUTPUT);
  pinMode(10, INPUT);

  SPCR |= _BV(SPE);
  SPI.attachInterrupt();
}

ISR(SPI_STC_vect) {
  char c = SPDR;

  if (c == '\n') {
    buffer[idx] = '\0';
    idx = 0;
    newData = true;
  } else {
    if (idx < 49) {
      buffer[idx++] = c;
    }
  }
}

void loop() {
  if (newData) {
    char temp[50];

    noInterrupts();
    strcpy(temp, (char*)buffer);
    newData = false;
    interrupts();

    Serial.print("Message: ");
    Serial.println(temp);
  }
}