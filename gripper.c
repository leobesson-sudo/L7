#include <xc.h>
#include "splash.h"
#include <stdio.h>
#include <string.h>
#include "gripper.h"
#include "GLCD.h"

#define _XTAL_FREQ 10000000
#define TOLERANCE 10
#define DEBOUNCE_TICKS 3
#define DISPLAY_TICKS 5

typedef enum
{
  MANUAL,
  AUTOMATIC
} gripper_mode_t;
typedef enum
{
  LOCAL,
  REMOTE
} control_t;
typedef enum
{
  DIAGNOSTIC,
  GRAPHICAL
} screen_t;
typedef enum
{
  STOPPED,
  OPENING,
  CLOSING
} movement_t;

typedef struct
{
  byte stable;
  byte candidate;
  byte since;
} button_t;

static unsigned int desired = 0, actual = 0;
static gripper_mode_t mode = MANUAL;
static control_t control = LOCAL;
static screen_t screen = DIAGNOSTIC;
static movement_t movement = STOPPED;

static volatile byte ticks10ms = 0;
static byte lastRefresh;
static button_t buttonRC2 = {0, 0, 0};
static button_t buttonRC3 = {0, 0, 0};
static button_t buttonRC4 = {0, 0, 0};

static void configPIC(void)
{
  ANSELA = 0x03;
  ANSELB = 0x00;
  ANSELC = 0x00;
  ANSELD = 0x00;
  ANSELE = 0x00;

  LATA = LATB = LATC = LATD = LATE = 0;

  TRISA = 0xFF;
  TRISB = 0x00;
  TRISC = 0xFF;
  TRISD = 0x00;
  TRISE = 0x04;
}

static void configADC(void)
{
  ADCON0 = 0x01;
  ADCON1 = 0x00;
  ADCON2 = 0x95;
}

static unsigned int readADC(byte channel)
{
  ADCON0bits.CHS = channel;
  ADCON0bits.GO = 1;
  while (ADCON0bits.GO)
    ;
  return ((unsigned int)ADRESH << 8) | ADRESL;
}

static void configTMR(void)
{
  INTCONbits.GIE = 0;
  RCONbits.IPEN = 0;
  T0CON = 0x02;
  TMR0H = 0xF3;
  TMR0L = 0xCB;
  INTCONbits.TMR0IF = 0;
  INTCONbits.TMR0IE = 1;
  T0CONbits.TMR0ON = 1;
  INTCONbits.GIE = 1;
}

static void __interrupt() ISR(void)
{
  if (INTCONbits.TMR0IE && INTCONbits.TMR0IF)
  {
    TMR0H = 0xF3;
    TMR0L = 0xCB;
    INTCONbits.TMR0IF = 0;
    ++ticks10ms;
  }
}

static byte buttonPressed(byte mask, button_t *button, byte now)
{
  byte current = (PORTC & mask) != 0;

  if (current != button->candidate)
  {
    button->candidate = current;
    button->since = now;
  }
  if (button->candidate != button->stable &&
      (byte)(now - button->since) >= DEBOUNCE_TICKS)
  {
    button->stable = button->candidate;
    return button->stable;
  }
  return 0;
}

static void updateStates(byte now)
{
  if (buttonPressed(0x04, &buttonRC2, now))
    mode = (mode == MANUAL) ? AUTOMATIC : MANUAL;
  if (buttonPressed(0x08, &buttonRC3, now))
    control = (control == LOCAL) ? REMOTE : LOCAL;
  if (buttonPressed(0x10, &buttonRC4, now))
    screen = (screen == DIAGNOSTIC) ? GRAPHICAL : DIAGNOSTIC;
}

static void setMovement(movement_t next)
{
  if (next == OPENING)
  {
    LATEbits.LATE1 = 0;
    LATEbits.LATE0 = 1;
  }
  else if (next == CLOSING)
  {
    LATEbits.LATE0 = 0;
    LATEbits.LATE1 = 1;
  }
  else
  {
    LATEbits.LATE0 = 0;
    LATEbits.LATE1 = 0;
  }
  movement = next;
}

static void automaticControl(void)
{
  int error = (int)desired - (int)actual;
  if (error > TOLERANCE)
    setMovement(OPENING);
  else if (error < -TOLERANCE)
    setMovement(CLOSING);
  else
    setMovement(STOPPED);
}

static void manualControl(void)
{
  if (PORTCbits.RC0 && !PORTCbits.RC1 && actual < 1023)
    setMovement(OPENING);
  else if (PORTCbits.RC1 && !PORTCbits.RC0 && actual > 0)
    setMovement(CLOSING);
  else
    setMovement(STOPPED);
}

static void updateControl(void)
{
  if (control == REMOTE)
    setMovement(STOPPED);
  else if (mode == MANUAL)
    manualControl();
  else
    automaticControl();
}

static void writeTxt(byte page, byte y, const char *s)
{
  while (*s && *s != '\n' && y < 25)
    putchGLCD(page, y++, *s++);
}

static void writeCentered(byte page, const char *s)
{
  byte length = (byte)strlen(s);
  if (length > 25)
    length = 25;
  writeTxt(page, (25 - length) / 2, s);
}

static void presentation(void)
{
  clearGLCD(0, 7, 0, 127);
  writeCentered(2, "L5 INDIVIDUAL");
  writeCentered(3, "-----------------");
  writeCentered(4, "Leo BESSON MORENO");
  __delay_ms(1000);
}

static void drawScreen(void)
{
  byte y;
  clearGLCD(0, 7, 0, 127);
  if (screen == DIAGNOSTIC)
  {
    writeCentered(0, "GRIPPER DIAGNOSTIC");
    writeCentered(1, "------------------");
    writeTxt(5, 1, "Desired:");
    writeTxt(6, 1, "Actual:");
  }
  else
  {
    writeCentered(0, "GRIPPER GRAPHIC");
    for (y = 8; y < 120; ++y)
      writeByte(2, y, 0xF0);
  }
}

static byte fingerByte(byte page, byte y, byte gap)
{
  int left, right;
  if (gap == 255)
    return 0;
  left = 56 - gap;
  right = 68 + gap;

  if (page == 3 || page == 4)
  {
    if ((y >= left && y < left + 4) ||
        (y >= right && y < right + 4))
      return 0xFF;
  }
  else if (page == 5)
  {
    if ((y >= left && y < left + 8) ||
        (y >= right - 4 && y < right + 4))
      return 0x0F;
  }
  return 0;
}

static void updateGripper(byte gap, byte previousGap)
{
  byte page, y, oldData, newData;
  for (page = 3; page <= 5; ++page)
  {
    for (y = 8; y < 120; ++y)
    {
      oldData = fingerByte(page, y, previousGap);
      newData = fingerByte(page, y, gap);
      if (oldData != newData)
        writeByte(page, y, newData);
    }
  }
}

static void updateGLCD(void)
{
  static unsigned int previousDesired = 1024;
  static unsigned int previousActual = 1024;
  static byte previousMode = 255, previousControl = 255;
  static byte previousScreen = 255, previousMovement = 255;
  static byte previousGap = 255;

  char buff[25];
  unsigned int desiredPercent, actualPercent;
  byte gap;

  if (screen != previousScreen)
  {
    drawScreen();
    previousDesired = previousActual = 1024;
    previousMode = previousControl = previousMovement = 255;
    previousGap = 255;
    previousScreen = screen;
  }

  if (mode != previousMode)
  {
    if (screen == DIAGNOSTIC)
      writeTxt(3, 1, mode == MANUAL ? "Mode: MANUAL   " : "Mode: AUTOMATIC");
    else
      writeTxt(1, 0, mode == MANUAL ? "MANUAL   " : "AUTOMATIC");
    previousMode = mode;
  }
  if (control != previousControl)
  {
    if (screen == DIAGNOSTIC)
      writeTxt(4, 1, control == LOCAL ? "Control: LOCAL " : "Control: REMOT ");
    else
      writeTxt(1, 12, control == LOCAL ? "LOCAL " : "REMOT ");
    previousControl = control;
  }

  if (screen == DIAGNOSTIC)
  {
    if (desired != previousDesired)
    {
      sprintf(buff, "%4u", desired);
      writeTxt(5, 10, buff);
      previousDesired = desired;
    }
    if (actual != previousActual)
    {
      sprintf(buff, "%4u", actual);
      writeTxt(6, 10, buff);
      previousActual = actual;
    }
  }
  else
  {
    desiredPercent = (unsigned long)desired * 100 / 1023;
    actualPercent = (unsigned long)actual * 100 / 1023;
    if (desiredPercent != previousDesired || actualPercent != previousActual)
    {
      sprintf(buff, "D:%3u%% A:%3u%%", desiredPercent, actualPercent);
      writeTxt(6, 1, buff);
      previousDesired = desiredPercent;
      previousActual = actualPercent;
    }

    gap = (byte)(actual * 44u / 1023u);
    if (gap != previousGap)
    {
      updateGripper(gap, previousGap);
      previousGap = gap;
    }
  }

  if (movement != previousMovement)
  {
    if (movement == OPENING)
      writeTxt(7, 1, "Motion: OPENING");
    else if (movement == CLOSING)
      writeTxt(7, 1, "Motion: CLOSING");
    else
      writeTxt(7, 1, "Motion: STOPPED");
    previousMovement = movement;
  }
}

void showSplash()
{
  for (int i = 0; i < 8; i++)
  {
    for (int j = 0; j < 128; j++)
    {
      writeByte(i, j, bitmap[i * 128 + j]);
    }
  }
}

void configUSART()
{
  TRISCbits.TRISC6 = 1;
  TRISCbits.TRISC7 = 1;

  TXSTA1bits.SYNC = 0;
  TXSTA1bits.TX9 = 0;
  TXSTA1bits.BRGH = 1;
  BAUDCON1bits.BRG16 = 1;

  SPBRGH1 = 0;
  SPBRG1 = 21;

  RCSTA1bits.SPEN = 1;
  TXSTA1bits.TXEN = 1;
  RCSTA1bits.CREN = 0;
}

void sendChar(char c)
{
  while (!PIR1bits.TX1IF)
    ;
  TXREG1 = c;
}

void sendString(const char *s)
{
  while (*s != '\0')
  {
    if (*s == '\n')
      sendChar('\r');

    sendChar(*s);
    s++;
  }
}

void gripperInit(void)
{
  configPIC();
  configADC();
  configUSART();
  showSplash();
  GLCDinit();
  clearGLCD(0, 7, 0, 127);
  setStartLine(0);
  showSplash();
  __delay_ms(1000);
  sendString(s0);
  sendString(s1);
  sendString(s2);
  sendString(s3);
  while (!TXSTA1bits.TRMT)
    ;
  clearGLCD(0, 7, 0, 127);
  presentation();
  configTMR();
  lastRefresh = (byte)(ticks10ms - DISPLAY_TICKS);
}

void gripperUpdate(void)
{
  byte now = ticks10ms;

  desired = readADC(0);
  actual = readADC(1);

  updateStates(now);
  updateControl();

  if ((byte)(now - lastRefresh) >= DISPLAY_TICKS)
  {
    lastRefresh = now;
    updateGLCD();
  }
}
