/*
|=============================================================
|   DIB_BOOT.H   -   Defines for BOOT
|
|=============================================================
*/

#define TRUE         1
#define FALSE        0

#define  ENB_VMON_FIX       1     // handle VDD bug (1=swap VDDMON threshold while programming)
// Note:  Some chips have a HW bug in that when they are reset, they force the VDD output
//        voltage to 2.2V instead of 2.6V.   If the VDDMON is setup for high threshold, then
//        the chip locks up in reset forever.   To fix this, we keep the reset threshold set
//        low __except__ while we are programming flash (lock/unlock).
//        Caution: if you Unlock and then reset, you'll hang...
//

/*  Version numbers follow form of:  x.yy
 |      x = major version:  0..9
 |      y = minor version: 00..99
 */
#define Boot_Version_Name   "DIB_BootLoader"
#define Boot_Version_Major     1
#define Boot_Version_Minor    11   /* Ver 1.11 */
#define Boot_Version_Year     11   /* base year 2000 */
#define Boot_Version_Month     9   /* Sept */
#define Boot_Version_Day      22

// *** Note: remember to change DIB_BOOTVER.A51 also ***

// *** Common Defines **
#if !defined(BYTE_DEF)
  typedef unsigned char BYTE;
  typedef unsigned int WORD;
  typedef unsigned long;
  #define BYTE_DEF
#endif

#if !defined(min)
  #define MAX(a,b) (((a) > (b)) ? (a) : (b))
  #define MIN(a,b) (((a) < (b)) ? (a) : (b))
  #define RANGE_LMT(a, l, h) (((a) > (h)) ? (h) : (((a) < (l)) ? (l) : (a)))
  /* note: this macro allows clean BYTE to WORD conversions (without hassles with sign extension */
  #define BTOW(msb, lsb)((((msb)&0xFF)<<8) | ((lsb)&0xFF))
#endif


#if !defined(LOWBYTE)
  #define LOWBYTE(word)   ((BYTE)( (word)&0xFF) )
  #define HIGHBYTE(word)  (LOWBYTE( (word)>>8 ) )
  #define DIM(x)          (sizeof(x) / sizeof(x[0]))
#endif

//-----------------------------------------------------------------------------
// Global CONSTANTS
//-----------------------------------------------------------------------------

#define BOOT_BASE        0x0000            // Start of BOOT code area
#define BOOT_END         0x0FFF            // End of BOOT code area

#define APP_BASE         0x1000            // Start of Application code (must be on even 512 byte boundary)
#define APP_SIZ_LOC      0x1006            // Location of App size field
#define APP_MAX_END      0xF7FF            // Maximum End of Application code
#define APP_SIZ_MAX      116               // Maximum possible APP code size blocks (512bytes)

//
//  Flash Memory Map:
//       0xFC00-FFFF reserved for SiLabs
//       0xFA00-FBFF reserved for flash lock byte
//       0xF800-F9FF NV application Data storage
//       0x1000-F7FF Application Code
//       0x0000-0FFF Boot Loader
//

// Boot version storage area
#define BootVersMinor ((BYTE code *) 0xFFC)
#define BootVersMajor ((BYTE code *) 0xFFD)


//  *** Global Values ***
//  These values are owned by BOOT.C module and
//  are "extern" to other modules.
//
#if defined(BOOT_C)
  #define  _EXTRN_            // inside CAMP.C module
#else
  #define  _EXTRN_  extern    // all other modules
#endif

_EXTRN_ bit   task_flg;
_EXTRN_ bit   boot_crc_ok;
_EXTRN_ bit   app_crc_ok;
_EXTRN_ BYTE xdata app_size;     // # of 512 byte blocks
_EXTRN_ WORD data app_end;       // last APP code addr
_EXTRN_ bit   app_found;
_EXTRN_ bit   autorun;
_EXTRN_ BYTE  timer;    /* 10msec tick timer  */
_EXTRN_ WORD xdata lock_key;    /* lock key, must be AA55 to execute flash operations */
_EXTRN_ bit   sw_rst_flg;       // 1=execute full Software reset
_EXTRN_ WORD xdata  app_crc;
_EXTRN_ WORD xdata  expected_app_crc;
_EXTRN_ WORD xdata  boot_crc;
_EXTRN_ WORD xdata  expected_boot_crc;
_EXTRN_ BYTE xdata  dipsw;
_EXTRN_ BYTE xdata  rst_src;    // image of RSTSRC reg at wakeup


// Device Name String
_EXTRN_ char DevName[]
 #if defined(BOOT_C)
  = Boot_Version_Name             // "DIB_BootLoader"
 #endif
;

/*  Port Usage - many unused pins tied to VIA pads noted: Vxx  */
sbit   VREF         = P0^0;   /* P0.0 VREF (analog) */
sbit   P0_1         = P0^1;   /* P0.1 TP1 via */
#define  TMR_ISR_BLIP   P0_1     /* blip each 10msec timer isr */
sbit   DE           = P0^2;   /* P0.2 Driver Enable (1=TX Enabled) */
sbit   RE_N         = P0^3;   /* P0.3 Receive Enable (0=RX Enabled) */
sbit   TX0          = P0^4;   /* P0.4 UART0 TX RS485 output */
sbit   RX0          = P0^5;   /* P0.5 UART0 RX RS485 input */
sbit   CAN_TX       = P0^6;   /* P0.6 CAN Comm */
sbit   CAN_RX       = P0^7;   /* P0.7 CAN Comm */

sbit   SE_ST        = P1^0;   /* P1.0 State of System E-Stop Output, 0=Run, 1=Stop */
sbit   LE_ST        = P1^1;   /* P1.1 Local E-Stop Input, 0=Run, 1=Stop */
sbit   SS_ST        = P1^2;   /* P1.2 State of System E-Stop at Device, 0=Run, 1=Stop */
sbit   EL_ST        = P1^3;   /* P1.3 State of ES continuity loop, 0=Loop Open (not connected), 1=Loop closed (device connected) */
sbit   LK_ST        = P1^4;   /* P1.4 State of System Lock going to device, 0=Lock, 1=Run */
sbit   SL_ST        = P1^5;   /* P1.5 State of System Lock at device, 0=Lock, 1=Run */
sbit   LL_ST        = P1^6;   /* P1.6 State of Local Lock from device, 0=Lock, 1=Run */
sbit   LP_ST        = P1^7;   /* P1.7 State of Lock continuity loop, 0=Loop Open (not connected), 1=Loop Closed (device connected) */

sbit   DO1          = P2^0;   /* P2.0 Digital Output #1, 0=Off (high), 1=On (low) */
sbit   DO2          = P2^1;   /* P2.1 Digital Output #2, 0=Off (high), 1=On (low) */
sbit   DO3          = P2^2;   /* P2.2 Digital Output #3, 0=Off (high), 1=On (low) */
sbit   DO4          = P2^3;   /* P2.3 Digital Output #4, 0=Off (high), 1=On (low) */
  #define  UART_BLIP   DO4       /* Test blip each UART ISR */
sbit   DI1          = P2^4;   /* P2.4 Digital Input #1, 0=Off (high), 1=On (low) */
sbit   DI2          = P2^5;   /* P2.5 Digital Input #2, 0=Off (high), 1=On (low) */
sbit   DI3          = P2^6;   /* P2.6 Digital Input #3, 0=Off (high), 1=On (low) */
sbit   DI4          = P2^7;   /* P2.7 Digital Input #4, 0=Off (high), 1=On (low) */

sbit   LED1_N       = P3^0;   /* P3.0 Status LED #1 Output, 0=On, 1=Off */
  #define  LINK_LED_N  LED1_N   /* RJ45 YELLOW Lamp */
sbit   LED2_N       = P3^1;   /* P3.1 Status LED #2 Output, 0=On, 1=Off */
  #define  STOP_LED_N  LED2_N   /* RJ45 GREEN LED */
sbit   P3_2         = P3^2;   /* P3.2 TP3 via */
  #define  MAIN_BLIP    P3_2      /* test Blip each main loop */
sbit   MON_V24      = P3^3;   /* P3.3 24V Voltage Monitor (analog) */
sbit   LED3_N       = P3^4;   /* P3.4 Status LED #3 Output, 0=On, 1=Off */
  #define  BLINK_LED_N  LED3_N
sbit   LED4_N       = P3^5;   /* P3.5 Status LED #4 Output, 0=On, 1=Off */
  #define  STAT_LED_N   LED4_N
sbit   LK_DRV_N     = P3^6;   /* P3.6 Lock Output Drive, 0=On (Unlock), 1=Off (Lock) */
sbit   P3_7         = P3^7;   /* P3.7 TP2 via */


// Note: P4 ports are not bit addressible
#define  DIPSW1       0x01    /* P4.0 DIPSW #1 Input, 0=On, 1=Off */
#define  DIPSW2       0x02    /* P4.1 DIPSW #2 Input, 0=On, 1=Off */
#define  DIPSW3       0x04    /* P4.2 DIPSW #3 Input, 0=On, 1=Off */
#define  DIPSW4       0x08    /* P4.3 DIPSW #4 Input, 0=On, 1=Off */
//     P4_4           0x10    /* P4.4 (spare) */
//     P4_5           0x20    /* P4.5 (spare) */
//     P4_6           0x40    /* P4.6 (spare) */
//     P4_7           0x80    /* P4.7 (spare) */

#undef _EXTRN_

/* Prototypes for functions in HP_BOOT.C */
/*** Function prototypes ***/
void main (void);
void init(void);
void delay(int dly);
void do_sw_reset(void);
void shut_down(void);

BYTE verify_app_crc(void);
BYTE chk_app(void);
void run_app(void);
void erase_flash(void);
void set_app_crc(void);
void flash_write(WORD addr, BYTE val);
BYTE flash_read(WORD addr);
BYTE verify_boot_crc(void);
void set_boot_crc(void);
WORD calc_code_crc(WORD base, WORD end);
BYTE flash_unlocked(void);
void flash_unlock(void);
void flash_lock(void);


/* end BOOT.H */
