/*!
 * @file Adafruit_SSD1306.cpp
 *
 * @mainpage Arduino library for monochrome OLEDs based on SSD1306 drivers.
 *
 * Stripped to I2C-only by Magnasci SRL for uRADMonitor KIT2.
 * All SPI code, bitbang code, port registers, and SPI constructors removed.
 *
 * Written by Limor Fried/Ladyada for Adafruit Industries.
 * BSD license, all text above must be included in any redistribution.
 */

#if defined(__AVR__) || defined(ARDUINO_ARCH_RTTHREAD)
#include <avr/pgmspace.h>
#elif defined(ARDUINO_ARDUINO_NANO33BLE) || \
    defined(ARDUINO_ARCH_MBED_RP2040) || defined(ARDUINO_ARCH_RP2040)
#include <api/deprecated-avr-comp/avr/pgmspace.h>
#elif defined(ESP8266) || defined(ESP32)
#include <pgmspace.h>
#else
#define pgm_read_byte(addr) (*(const unsigned char *)(addr))
#endif

#if !defined(__ARM_ARCH) && !defined(ENERGIA) && !defined(ESP8266) && \
    !defined(ESP32) && !defined(__arc__) && !defined(__RL78__) && \
    !defined(CH32V20x) && !defined(PICO_RISCV)
#include <util/delay.h>
#endif

#include "Adafruit_SSD1306.h"
#include "splash.h"
#include <Adafruit_GFX.h>

// I2C buffer size detection
#if defined(I2C_BUFFER_LENGTH)
#define WIRE_MAX min(256, I2C_BUFFER_LENGTH)
#elif defined(BUFFER_LENGTH)
#define WIRE_MAX min(256, BUFFER_LENGTH)
#elif defined(SERIAL_BUFFER_SIZE)
#define WIRE_MAX min(255, SERIAL_BUFFER_SIZE - 1)
#else
#define WIRE_MAX 32
#endif

#define ssd1306_swap(a, b) (((a) ^= (b)), ((b) ^= (a)), ((a) ^= (b)))

#if ARDUINO >= 100
#define WIRE_WRITE wire->write
#else
#define WIRE_WRITE wire->send
#endif

#if (ARDUINO >= 157) && !defined(ARDUINO_STM32_FEATHER)
#define SETWIRECLOCK wire->setClock(wireClk)
#define RESWIRECLOCK wire->setClock(restoreClk)
#else
#define SETWIRECLOCK
#define RESWIRECLOCK
#endif

// I2C-only transaction macros
#define TRANSACTION_START SETWIRECLOCK;
#define TRANSACTION_END   RESWIRECLOCK;

// CONSTRUCTOR, DESTRUCTOR -------------------------------------------------

/*!
    @brief  Constructor for I2C-interfaced SSD1306 displays.
    @param  w         Display width in pixels
    @param  h         Display height in pixels
    @param  twi       Pointer to TwoWire instance (default &Wire)
    @param  rst_pin   Reset pin, or -1 if not used
    @param  clkDuring I2C speed during SSD1306 transfers (default 400kHz)
    @param  clkAfter  I2C speed after transfers (default 100kHz)
*/
Adafruit_SSD1306::Adafruit_SSD1306(uint8_t w, uint8_t h, TwoWire *twi,
                                   int8_t rst_pin, uint32_t clkDuring,
                                   uint32_t clkAfter)
    : Adafruit_GFX(w, h), wire(twi ? twi : &Wire), buffer(NULL),
      rstPin(rst_pin)
#if ARDUINO >= 157
      , wireClk(clkDuring), restoreClk(clkAfter)
#endif
{
}

/*!
    @brief  Destructor — frees the display buffer.
*/
Adafruit_SSD1306::~Adafruit_SSD1306(void) {
  if (buffer) {
    free(buffer);
    buffer = NULL;
  }
}

// LOW-LEVEL I2C UTILS -----------------------------------------------------

/*!
    @brief  Send a single command byte over I2C.
    @param  c   Command byte
*/
void Adafruit_SSD1306::ssd1306_command1(uint8_t c) {
  wire->beginTransmission(i2caddr);
  WIRE_WRITE((uint8_t)0x00); // Co = 0, D/C = 0
  WIRE_WRITE(c);
  wire->endTransmission();
}

/*!
    @brief  Send a list of command bytes from PROGMEM over I2C.
    @param  c   Pointer to command list in PROGMEM
    @param  n   Number of commands
*/
void Adafruit_SSD1306::ssd1306_commandList(const uint8_t *c, uint8_t n) {
  wire->beginTransmission(i2caddr);
  WIRE_WRITE((uint8_t)0x00); // Co = 0, D/C = 0
  uint16_t bytesOut = 1;
  while (n--) {
    if (bytesOut >= WIRE_MAX) {
      wire->endTransmission();
      wire->beginTransmission(i2caddr);
      WIRE_WRITE((uint8_t)0x00);
      bytesOut = 1;
    }
    WIRE_WRITE(pgm_read_byte(c++));
    bytesOut++;
  }
  wire->endTransmission();
}

/*!
    @brief  Public wrapper for ssd1306_command1() with transaction handling.
    @param  c   Command byte
*/
void Adafruit_SSD1306::ssd1306_command(uint8_t c) {
  TRANSACTION_START
  ssd1306_command1(c);
  TRANSACTION_END
}

// INIT --------------------------------------------------------------------

/*!
    @brief  Allocate buffer and initialize the SSD1306 display.
    @param  vcs         VCC selection (SSD1306_SWITCHCAPVCC or SSD1306_EXTERNALVCC)
    @param  addr        I2C address (0 = auto: 0x3C for 32px, 0x3D for others)
    @param  reset       If true, perform hardware reset via rst pin
    @param  periphBegin If true, call Wire.begin()
    @return true on success, false if buffer allocation fails
*/
bool Adafruit_SSD1306::begin(uint8_t vcs, uint8_t addr, bool reset,
                             bool periphBegin) {

  if ((!buffer) && !(buffer = (uint8_t *)malloc(WIDTH * ((HEIGHT + 7) / 8))))
    return false;

  clearDisplay();

#ifndef SSD1306_NO_SPLASH
    drawBitmap((WIDTH - splash1_width) / 2, (HEIGHT - splash1_height) / 2,
               splash1_data, splash1_width, splash1_height, 1);
  
#endif

  vccstate = vcs;

  // I2C address: auto-detect based on height if not specified
  i2caddr = addr ? addr : ((HEIGHT == 32) ? 0x3C : 0x3D);

  if (periphBegin) {
    wire->begin();
#ifdef WIRE_HAS_TIMEOUT
    wire->setWireTimeout(25000, true);
#endif
  }

  // Reset SSD1306 if requested and reset pin specified
  if (reset && (rstPin >= 0)) {
    pinMode(rstPin, OUTPUT);
    digitalWrite(rstPin, HIGH);
    delay(1);
    digitalWrite(rstPin, LOW);
    delay(10);
    digitalWrite(rstPin, HIGH);
  }

  TRANSACTION_START

  // Init sequence
  static const uint8_t PROGMEM init1[] = {
      SSD1306_DISPLAYOFF,
      SSD1306_SETDISPLAYCLOCKDIV,
      0x80,
      SSD1306_SETMULTIPLEX};
  ssd1306_commandList(init1, sizeof(init1));
  ssd1306_command1(HEIGHT - 1);

  static const uint8_t PROGMEM init2[] = {
      SSD1306_SETDISPLAYOFFSET,
      0x0,
      SSD1306_SETSTARTLINE | 0x0,
      SSD1306_CHARGEPUMP};
  ssd1306_commandList(init2, sizeof(init2));

  ssd1306_command1((vccstate == SSD1306_EXTERNALVCC) ? 0x10 : 0x14);

  static const uint8_t PROGMEM init3[] = {
      SSD1306_MEMORYMODE,
      0x00,
      SSD1306_SEGREMAP | 0x1,
      SSD1306_COMSCANDEC};
  ssd1306_commandList(init3, sizeof(init3));

  uint8_t comPins = 0x02;
  contrast = 0x8F;

  if ((WIDTH == 128) && (HEIGHT == 32)) {
    comPins = 0x02;
    contrast = 0x8F;
  } else if ((WIDTH == 128) && (HEIGHT == 64)) {
    comPins = 0x12;
    contrast = (vccstate == SSD1306_EXTERNALVCC) ? 0x9F : 0xCF;
  } else if ((WIDTH == 96) && (HEIGHT == 16)) {
    comPins = 0x2;
    contrast = (vccstate == SSD1306_EXTERNALVCC) ? 0x10 : 0xAF;
  } else if ((WIDTH == 64) && (HEIGHT == 32)) {
    comPins = 0x12;
    contrast = (vccstate == SSD1306_EXTERNALVCC) ? 0x10 : 0xCF;
  }

  ssd1306_command1(SSD1306_SETCOMPINS);
  ssd1306_command1(comPins);
  ssd1306_command1(SSD1306_SETCONTRAST);
  ssd1306_command1(contrast);

  ssd1306_command1(SSD1306_SETPRECHARGE);
  ssd1306_command1((vccstate == SSD1306_EXTERNALVCC) ? 0x22 : 0xF1);
  static const uint8_t PROGMEM init5[] = {
      SSD1306_SETVCOMDETECT,
      0x40,
      SSD1306_DISPLAYALLON_RESUME,
      SSD1306_NORMALDISPLAY,
      SSD1306_DEACTIVATE_SCROLL,
      SSD1306_DISPLAYON};
  ssd1306_commandList(init5, sizeof(init5));

  TRANSACTION_END

  return true;
}

// DRAWING -----------------------------------------------------------------

void Adafruit_SSD1306::drawPixel(int16_t x, int16_t y, uint16_t color) {
  if ((x >= 0) && (x < width()) && (y >= 0) && (y < height())) {
    switch (getRotation()) {
    case 1: ssd1306_swap(x, y); x = WIDTH - x - 1; break;
    case 2: x = WIDTH - x - 1; y = HEIGHT - y - 1; break;
    case 3: ssd1306_swap(x, y); y = HEIGHT - y - 1; break;
    }
    switch (color) {
    case SSD1306_WHITE:   buffer[x + (y / 8) * WIDTH] |=  (1 << (y & 7)); break;
    case SSD1306_BLACK:   buffer[x + (y / 8) * WIDTH] &= ~(1 << (y & 7)); break;
    case SSD1306_INVERSE: buffer[x + (y / 8) * WIDTH] ^=  (1 << (y & 7)); break;
    }
  }
}

void Adafruit_SSD1306::clearDisplay(void) {
  memset(buffer, 0, WIDTH * ((HEIGHT + 7) / 8));
}

void Adafruit_SSD1306::drawFastHLine(int16_t x, int16_t y, int16_t w,
                                     uint16_t color) {
  bool bSwap = false;
  switch (rotation) {
  case 1: bSwap = true; ssd1306_swap(x, y); x = WIDTH - x - 1; break;
  case 2: x = WIDTH - x - 1; y = HEIGHT - y - 1; x -= (w - 1); break;
  case 3: bSwap = true; ssd1306_swap(x, y); y = HEIGHT - y - 1; y -= (w - 1); break;
  }
  if (bSwap) drawFastVLineInternal(x, y, w, color);
  else       drawFastHLineInternal(x, y, w, color);
}

void Adafruit_SSD1306::drawFastHLineInternal(int16_t x, int16_t y, int16_t w,
                                             uint16_t color) {
  if ((y >= 0) && (y < HEIGHT)) {
    if (x < 0) { w += x; x = 0; }
    if ((x + w) > WIDTH) { w = (WIDTH - x); }
    if (w > 0) {
      uint8_t *pBuf = &buffer[(y / 8) * WIDTH + x], mask = 1 << (y & 7);
      switch (color) {
      case SSD1306_WHITE:   while (w--) { *pBuf++ |=  mask; }; break;
      case SSD1306_BLACK:   mask = ~mask; while (w--) { *pBuf++ &= mask; }; break;
      case SSD1306_INVERSE: while (w--) { *pBuf++ ^=  mask; }; break;
      }
    }
  }
}

void Adafruit_SSD1306::drawFastVLine(int16_t x, int16_t y, int16_t h,
                                     uint16_t color) {
  bool bSwap = false;
  switch (rotation) {
  case 1: bSwap = true; ssd1306_swap(x, y); x = WIDTH - x - 1; x -= (h - 1); break;
  case 2: x = WIDTH - x - 1; y = HEIGHT - y - 1; y -= (h - 1); break;
  case 3: bSwap = true; ssd1306_swap(x, y); y = HEIGHT - y - 1; break;
  }
  if (bSwap) drawFastHLineInternal(x, y, h, color);
  else       drawFastVLineInternal(x, y, h, color);
}

void Adafruit_SSD1306::drawFastVLineInternal(int16_t x, int16_t __y,
                                             int16_t __h, uint16_t color) {
  if ((x >= 0) && (x < WIDTH)) {
    if (__y < 0) { __h += __y; __y = 0; }
    if ((__y + __h) > HEIGHT) { __h = (HEIGHT - __y); }
    if (__h > 0) {
      uint8_t y = __y, h = __h;
      uint8_t *pBuf = &buffer[(y / 8) * WIDTH + x];

      uint8_t mod = (y & 7);
      if (mod) {
        mod = 8 - mod;
        static const uint8_t PROGMEM premask[8] = {
            0x00, 0x80, 0xC0, 0xE0, 0xF0, 0xF8, 0xFC, 0xFE};
        uint8_t mask = pgm_read_byte(&premask[mod]);
        if (h < mod) mask &= (0XFF >> (mod - h));
        switch (color) {
        case SSD1306_WHITE:   *pBuf |=  mask; break;
        case SSD1306_BLACK:   *pBuf &= ~mask; break;
        case SSD1306_INVERSE: *pBuf ^=  mask; break;
        }
        pBuf += WIDTH;
      }

      if (h >= mod) {
        h -= mod;
        if (h >= 8) {
          if (color == SSD1306_INVERSE) {
            do { *pBuf ^= 0xFF; pBuf += WIDTH; h -= 8; } while (h >= 8);
          } else {
            uint8_t val = (color != SSD1306_BLACK) ? 255 : 0;
            do { *pBuf = val; pBuf += WIDTH; h -= 8; } while (h >= 8);
          }
        }
        if (h) {
          mod = h & 7;
          static const uint8_t PROGMEM postmask[8] = {
              0x00, 0x01, 0x03, 0x07, 0x0F, 0x1F, 0x3F, 0x7F};
          uint8_t mask = pgm_read_byte(&postmask[mod]);
          switch (color) {
          case SSD1306_WHITE:   *pBuf |=  mask; break;
          case SSD1306_BLACK:   *pBuf &= ~mask; break;
          case SSD1306_INVERSE: *pBuf ^=  mask; break;
          }
        }
      }
    }
  }
}

bool Adafruit_SSD1306::getPixel(int16_t x, int16_t y) {
  if ((x >= 0) && (x < width()) && (y >= 0) && (y < height())) {
    switch (getRotation()) {
    case 1: ssd1306_swap(x, y); x = WIDTH - x - 1; break;
    case 2: x = WIDTH - x - 1; y = HEIGHT - y - 1; break;
    case 3: ssd1306_swap(x, y); y = HEIGHT - y - 1; break;
    }
    return (buffer[x + (y / 8) * WIDTH] & (1 << (y & 7)));
  }
  return false;
}

uint8_t *Adafruit_SSD1306::getBuffer(void) { return buffer; }

// DISPLAY REFRESH ---------------------------------------------------------

void Adafruit_SSD1306::display(void) {
  TRANSACTION_START
  static const uint8_t PROGMEM dlist1[] = {
      SSD1306_PAGEADDR, 0, 0xFF,
      SSD1306_COLUMNADDR};
  ssd1306_commandList(dlist1, sizeof(dlist1));

  if (WIDTH == 64) {
    ssd1306_command1(0x20);
    ssd1306_command1(0x20 + WIDTH - 1);
  } else {
    ssd1306_command1(0);
    ssd1306_command1(WIDTH - 1);
  }

#if defined(ESP8266)
  yield();
#endif
  uint16_t count = WIDTH * ((HEIGHT + 7) / 8);
  uint8_t *ptr = buffer;
  wire->beginTransmission(i2caddr);
  WIRE_WRITE((uint8_t)0x40);
  uint16_t bytesOut = 1;
  while (count--) {
    if (bytesOut >= WIRE_MAX) {
      wire->endTransmission();
      wire->beginTransmission(i2caddr);
      WIRE_WRITE((uint8_t)0x40);
      bytesOut = 1;
    }
    WIRE_WRITE(*ptr++);
    bytesOut++;
  }
  wire->endTransmission();
  TRANSACTION_END
#if defined(ESP8266)
  yield();
#endif
}

// SCROLLING ---------------------------------------------------------------

void Adafruit_SSD1306::startscrollright(uint8_t start, uint8_t stop) {
  TRANSACTION_START
  static const uint8_t PROGMEM scrollList1a[] = {
      SSD1306_RIGHT_HORIZONTAL_SCROLL, 0X00};
  ssd1306_commandList(scrollList1a, sizeof(scrollList1a));
  ssd1306_command1(start);
  ssd1306_command1(0X00);
  ssd1306_command1(stop);
  static const uint8_t PROGMEM scrollList1b[] = {0X00, 0XFF,
                                                 SSD1306_ACTIVATE_SCROLL};
  ssd1306_commandList(scrollList1b, sizeof(scrollList1b));
  TRANSACTION_END
}

void Adafruit_SSD1306::startscrollleft(uint8_t start, uint8_t stop) {
  TRANSACTION_START
  static const uint8_t PROGMEM scrollList2a[] = {SSD1306_LEFT_HORIZONTAL_SCROLL,
                                                 0X00};
  ssd1306_commandList(scrollList2a, sizeof(scrollList2a));
  ssd1306_command1(start);
  ssd1306_command1(0X00);
  ssd1306_command1(stop);
  static const uint8_t PROGMEM scrollList2b[] = {0X00, 0XFF,
                                                 SSD1306_ACTIVATE_SCROLL};
  ssd1306_commandList(scrollList2b, sizeof(scrollList2b));
  TRANSACTION_END
}

void Adafruit_SSD1306::startscrolldiagright(uint8_t start, uint8_t stop) {
  TRANSACTION_START
  static const uint8_t PROGMEM scrollList3a[] = {
      SSD1306_SET_VERTICAL_SCROLL_AREA, 0X00};
  ssd1306_commandList(scrollList3a, sizeof(scrollList3a));
  ssd1306_command1(HEIGHT);
  static const uint8_t PROGMEM scrollList3b[] = {
      SSD1306_VERTICAL_AND_RIGHT_HORIZONTAL_SCROLL, 0X00};
  ssd1306_commandList(scrollList3b, sizeof(scrollList3b));
  ssd1306_command1(start);
  ssd1306_command1(0X00);
  ssd1306_command1(stop);
  static const uint8_t PROGMEM scrollList3c[] = {0X01, SSD1306_ACTIVATE_SCROLL};
  ssd1306_commandList(scrollList3c, sizeof(scrollList3c));
  TRANSACTION_END
}

void Adafruit_SSD1306::startscrolldiagleft(uint8_t start, uint8_t stop) {
  TRANSACTION_START
  static const uint8_t PROGMEM scrollList4a[] = {
      SSD1306_SET_VERTICAL_SCROLL_AREA, 0X00};
  ssd1306_commandList(scrollList4a, sizeof(scrollList4a));
  ssd1306_command1(HEIGHT);
  static const uint8_t PROGMEM scrollList4b[] = {
      SSD1306_VERTICAL_AND_LEFT_HORIZONTAL_SCROLL, 0X00};
  ssd1306_commandList(scrollList4b, sizeof(scrollList4b));
  ssd1306_command1(start);
  ssd1306_command1(0X00);
  ssd1306_command1(stop);
  static const uint8_t PROGMEM scrollList4c[] = {0X01, SSD1306_ACTIVATE_SCROLL};
  ssd1306_commandList(scrollList4c, sizeof(scrollList4c));
  TRANSACTION_END
}

void Adafruit_SSD1306::stopscroll(void) {
  TRANSACTION_START
  ssd1306_command1(SSD1306_DEACTIVATE_SCROLL);
  TRANSACTION_END
}

// SETTINGS ----------------------------------------------------------------

void Adafruit_SSD1306::invertDisplay(bool i) {
  TRANSACTION_START
  ssd1306_command1(i ? SSD1306_INVERTDISPLAY : SSD1306_NORMALDISPLAY);
  TRANSACTION_END
}

void Adafruit_SSD1306::dim(bool dim) {
  TRANSACTION_START
  ssd1306_command1(SSD1306_SETCONTRAST);
  ssd1306_command1(dim ? 0 : contrast);
  TRANSACTION_END
}