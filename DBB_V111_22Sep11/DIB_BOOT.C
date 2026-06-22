/*  DIB_BOOT.C
|=========================================================================
|
|  DIB_BOOT.C  - Device Interface Board Boot Loader
|
|  This routine handles the BOOTUP and transfer to application code.
|  It will:
|     1)  If BOOT and App checksums are valid, then
|         it will run the APP.
|     2)  Else it will stop in the Boot Loader mode.
|     3)  Boot Load mode provides these functions:
|          a) Communicate with master via RS485 serial link
|          b) Execute commands from link to support loading
|             new application version, including:
|               * erase application FLASH area
|               * Load HEX file to application area
|               * set APP CHECKSUM value
|               * Edit NV Data
|     4)  The APP can also get back into BOOT mode by jumping to
|         addr 0x00AB.
|
|  The application code must be setup to start at APP_BASE (0x1000).  This
|  can be handled by:
|     a)  Added linker command line option:   CODE(0x1000-0xF7FF)
|         Set range to agree with start and end values.
|     b)  Move interrupt vectors by adding Compiler option:  IV(0x1000)
|     c)  Move reset jump vector in startup.A51
|                         CSEG    AT      0x1000
|         ?C_STARTUP:     LJMP    STARTUP1
|
|  This size of the application is set by a byte stored at absolute
|  location 0x1007.  This is the number of 512byte flash blocks.
|
|  To build HEX file, after building normal OMF file, from a command line prompt:
|      C:\KEIL\C51\BIN\OH51  {app}.omf
|  where {app}.omf is the name of the applications OMF file.   This will produce
|  a file with the same base name {app}.HEX.
|
|  A checksum value can be appended to the HEX file using the LCHEX.EXE utility or
|  it can be set using the 'C' command of this boot rom menu, after loading the
|  HEX file.   Note that if this checksum is NEVER set, and remains 0xFFFF, then
|  the BOOT rom will also allow this as valid and run the app.   This allows
|  loading the application with the normal CYGNAL IDE and JTAG pod instead of
|  hex loading.    Once the code is finalized, then the checksum should be
|  set and documented.
|
|  BOOT Loader code uses hardware register bit flag TB80 (TCON0.4) for it's own
|  use.   Application should either clear this flag to 0.   This precludes
|  the use of 9-bit UART modes.
|
|
|  Routines in this module:
|   MAIN()  -  main loop
|   ERASE_FLASH() - erase application area of FLASH
|   HEX_LOAD() - load one HEX record into FLASH
|   INIT() - system initialization
|   TIMER0_ISR()  -  Timer 0 interrupt service routine
|   DELAY() -  delay 10msec x N
|   VERIFY_APP_CRC() -  verify application CRC is valid
|   SET_APP_CRC() -  compute and store APP CRC bytes
|   CALC_APP_CRC() -  compute CRC of application
|   CHK_APP()  -  check for erased FLASH
|   RUN_APP() - launch application code
|   SHOW_VERS()  - print program version string on debug port
|   VERIFY_BOOT_CRC() -  compute CRC of BOOT code bank
|   SET_BOOT_CRC() -  compute and store BOOT CRC bytes
|   DO_SW_RESET()  -   execute software reset
|   SHUT_DOWN()  -   turn off everything
|   FLASH_LOCK()  -  Lock Flash
|   FLASH_UNLOCK()  -  UnLock Flash
|
|
|
|  Tools:  Keil C51 compiler
|
|
|=========================================================================
*/

#include "compiler_defs.h"    // Compiler macros
#include "C8051F500_defs.h"   // Register Defines

#define BOOT_C           // We are inside BOOT.C
#include "dib_boot.h"     // global defines
#undef BOOT_C

#include "dib_comm.h"     // comm routines
#include "dib_cfg.h"      // Config routines

#define  SKIP_BOOT_CRC      0      // 0=Normal, 1=Skip BOOT CRC check



/*
|----------------------------------------------------
|   MAIN() - main loop task
|----------------------------------------------------
*/
void main (void)
{
    BYTE sec_scaler;

    /* Enter here after ASM startup code clears memory.
    |  This requires about 188ms because the OSC is running
    |  slow up till now.  (could be changed in ASM if needed)
    */


    rst_src = RSTSRC;   // remember Reset Source for debugging

    lock_key = 0;      // Lockout flash operations
    /* TB80 is set when we re-enter BOOT rom from application
     | and restricts us from AUTORUN mode.
     */
    if(TBX0)
       autorun = 0;
    else
       autorun = 1;

    init();


    /* Check BOOT checksum */
    BLINK_LED_N = 0;   
    boot_crc_ok = verify_boot_crc();    // 45ms
    BLINK_LED_N = 1;   

    /* look for APP at APP_BASE */
    if(chk_app()){
        app_found = 1;
        BLINK_LED_N = 0;  
        app_crc_ok = verify_app_crc();   // 672ms
        BLINK_LED_N = 1;  
    }
    else{
        app_found = 0;
        app_crc_ok = 0;
    }

    // DIPSW #4 OFF means stop in BootLoader
    dipsw = (~P4) & 0x0F;  // (all)


    // Note: Reset time is about 900 msec to this point..

    /* Automatically Launch APP if everything is OK to go */
    if( !(dipsw & DIPSW4)  /* DIPSW4 = ON */
       && app_found
       && boot_crc_ok
       && app_crc_ok
       && autorun){
        run_app();
    }

    // Now allow interrupts
    EA = 1;          /* from now on, interrupts enabled */

    /* Otherwise run BOOT menu */
    while (1){

        // process any received commands from Master Controller
        comm_update();

        if(task_flg){   /* every 10msec */
            MAIN_BLIP = 1;   // On each 10msec task
            task_flg = 0;
            if(sec_scaler == 0){
                if(BLINK_LED_N){  // currently OFF
                    sec_scaler = 1;  // short ON time
                    BLINK_LED_N = 0;   // Now on
                }
                else {
                    sec_scaler = 49;  // long off time
                    BLINK_LED_N = 1;   // Now off
                }
            }
            else{
                sec_scaler--;
            }

            dipsw = (~P4) & 0x0F;  // (all)

            MAIN_BLIP = 0;
        }

        /* Execute Software Reset if commanded */
        if(sw_rst_flg){
             do_sw_reset();  /* Reset Whole System */
             sw_rst_flg = 0;   // likely won't get here...
        }


   } // end while

} // end main



/*
|------------------------------------------------------------
|   INIT() - system initialization
|
|   This routine is called once immediately after wakeup to
|   initialize the processor and all required routines.
|
|   In general we want to do the minimum initialization here
|   that is needed to get up and running.  The application
|   code will handle the remaining init.
|
| Note: Pay special attention to SFRPAGE usage.
|       Required SFRPAGE is shown (page) for each SFR here.
|------------------------------------------------------------
*/
void init(void){


    SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */

    // disable watchdog timer
    PCA0MD &= ~0x40;     /* (0) disable watchdog timer */

    // Disable *all* interrupts
    IE = 0x00;          /* (all) EA = 0 */
    IP = 0x00;          /* (all) all low priority */
    EIE1 = 0x00;        /* (all)  disable all extended interrupts */
    EIP1 = 0x00;        /* (0, F) */
    EIE2 = 0x00;        /* (all) */
    EIP2 = 0x00;        /* (0, F) */


    //  Select Voltage Regulator
    REG0CN = 0x10;    /* Enable Regulator at 2.6V (high-required for flash prog) */


#if ENB_VMON_FIX
    // Note: this F5xx chip seems to have a silicon bug in that on reset
    //       the VDD reg is forced back to 2.3V, but if the reset monitor
    //       was set for 2.3V, then it goes into lockup reset.
    //       Even the debugger attaching causes a reset and then latchup.
    // For now, leave threshold to 1.75V and hope there are no brownouts
    //       during FLASH programming.
    //
    VDM0CN = 0x80;    /* VDMEN = 1, VDMLVL=0 Vrst-low=1.75V  */
#else  // F500 chip
    VDM0CN = 0xA0;    /* VDMEN = 1, VDMLVL=1 Vrst-high=2.3V  */
#endif




    P0MAT = 0xFF;     // (0) Match Reg not used
    P0MASK = 0x00;    // (0) No Match pins enabled
    P1MAT = 0xFF;     // (0) Match Reg not used
    P1MASK = 0x00;    // (0) No Match pins enabled
    P2MAT = 0xFF;     // (0) Match Reg not used
    P2MASK = 0x00;    // (0) No Match pins enabled
    P3MAT = 0xFF;     // (0) Match Reg not used
    P3MASK = 0x00;    // (0) No Match pins enabled

    SFRPAGE = CONFIG_PAGE;        //Port SFR's on Configuration page (0F)

    //  Configure I/O pins
    P0MDIN = 0xFE;    // (F) 0:Analog, 1:digital */
    P0MDOUT = 0x5E;   // (F) 1:push-pull outputs, 0:open-drain/inputs
    P0 = 0xF9;        // 1:output high (or input), 0:output low
    P0SKIP = 0xCF;    // (F) 1:skip, 0:don't skip */
                      //              dig out hl skp
                      // P0.7 [0x80] = 1   0   1  1  CAN_RX = input
                      // P0.6 [0x40] = 1   1   1  1  CAN_TX = output
                      // P0.5 [0x20] = 1   0   1  0  RX0 = input
                      // P0.4 [0x10] = 1   1   1  0  TX0 = output
                      // P0.3 [0x08] = 1   1   1  1  RE_N = output
                      // P0.2 [0x04] = 1   1   0  1  DE = output
                      // P0.1 [0x02] = 1   1   0  1  P0_1 = Blip output
                      // P0.0 [0x01] = 0   0   1  1  VREF = analog output


    P1MDIN = 0xFF;    // (F) 0:Analog, 1:digital */
    P1MDOUT = 0x00;   // (F) 1:push-pull outputs, 0:open-drain/inputs
    P1 = 0xFF;        // 1:output high (or input), 0:output low
    P1SKIP = 0xFF;    // (F) 1:skip, 0:don't skip */
                      //              dig out hl skp
                      // P1.7 [0x80] = 1   0   1  1  LP_ST input
                      // P1.6 [0x40] = 1   0   1  1  LL_ST input
                      // P1.5 [0x20] = 1   0   1  1  SL_ST input
                      // P1.4 [0x10] = 1   0   1  1  LK_ST input
                      // P1.3 [0x08] = 1   0   1  1  EL_ST input
                      // P1.2 [0x04] = 1   0   1  1  SS_ST input
                      // P1.1 [0x02] = 1   0   1  1  LE_ST input
                      // P1.0 [0x01] = 1   0   1  1  SE_ST input

    P2MDIN = 0xFF;    // (F) 0:Analog, 1:digital */
    P2MDOUT = 0x0F;   // (F) 1:push-pull outputs, 0:open-drain/inputs
    P2 = 0xF0;        // 1:output high (or input), 0:output low
    P2SKIP = 0xFF;    // (F) 1:skip, 0:don't skip */
                      //              dig out hl skp
                      // P2.7 [0x80] = 1   0   1  1  DI4 input
                      // P2.6 [0x40] = 1   0   1  1  DI3 input
                      // P2.5 [0x20] = 1   0   1  1  DI2 input
                      // P2.4 [0x10] = 1   0   1  1  DI2 input
                      // P2.3 [0x08] = 1   1   0  1  D04 output
                      // P2.2 [0x04] = 1   1   0  1  D03 output
                      // P2.1 [0x02] = 1   1   0  1  D02 output
                      // P2.0 [0x01] = 1   1   0  1  D01 output


    P3MDIN = 0xF7;    // (F) 0:Analog, 1:digital */
    P3MDOUT = 0x77;   // (F) 1:push-pull outputs, 0:open-drain/inputs
    P3 = 0xFB;        // 1:output high (or input), 0:output low
    P3SKIP = 0xFF;    // (F) 1:skip, 0:don't skip */
                      //              dig out hl skp
                      // P3.7 [0x80] = 1   0   1  1  P3_7 Blip (input)
                      // P3.6 [0x40] = 1   1   1  1  LK_DRV_N Output
                      // P3.5 [0x20] = 1   1   1  1  LED4_N Output
                      // P3.4 [0x10] = 1   1   1  1  LED3_N Output
                      // P3.3 [0x08] = 0   0   1  1  MON_V24 Analog Input
                      // P3.2 [0x04] = 1   1   0  1  P3_2 Blip Output
                      // P3.1 [0x02] = 1   1   1  1  LED2_N Output
                      // P3.0 [0x01] = 1   1   1  1  LED1_N Output

    P4MDOUT = 0xF0;   // (F) 1:push-pull outputs, 0:open-drain/inputs
    P4 = 0x0F;        // 1:output high (or input), 0:output low
                      //              out hl
                      // P4.7 [0x80] = 1   0   P4_7 spare
                      // P4.6 [0x40] = 1   0   P4_6 spare
                      // P4.5 [0x20] = 1   0   P4_5 spare
                      // P4.4 [0x10] = 1   0   P4_4 spare
                      // P4.3 [0x08] = 0   1   DIPSW4 Input
                      // P4.2 [0x04] = 0   1   DIPSW3 Input
                      // P4.1 [0x02] = 0   1   DIPSW2 Input
                      // P4.0 [0x01] = 0   1   DIPSW1 Input

    /*
    |      XBR0.7 = CP1AE, 0=disable Async CP1
    |      XBR0.6 = CP1E, 0=disable CP1
    |      XBR0.5 = CP0AE, 0=disable Async CP0
    |      XBR0.4 = CP0E, 0=Disable CP0
    |      XBR0.3 = SMB0E, 0=Disable SMB
    |      XBR0.2 = SPIOE, 0=Disable SPI
    |      XBR0.1 = CAN0E, 0=Disable CAN
    |      XBR0.0 = URT0E, 1=Enable UART0
    */
    XBR0 = 0x01;     /* (F) enable: UART0 */

    /*
    |      XBR1.7 = T1E, 0=disable T1
    |      XBR1.6 = T0E, 0=disable T0
    |      XBR1.5 = ECIE, 0 =disable PCA0 External counter input
    |      XBR1.4 = PCA0ME.2, 0    000=CEX0, CEX1, CEX2, CEX3, CEX4 disabled
    |      XBR1.3 = PCA0ME.1, 0
    |      XBR1.2 = PCA0ME.0, 0
    |      XBR1.1 = SYSCKE, 0=disable SYSCLK output
    |      XBR1.0 = reserved, 0
    */
    XBR1 = 0x00;     /* (F)  */


    /*
    |      XBR2.7 = WEAKPUD, 0=enable weak pullups
    |      XBR2.6 = XBARE, 1=Enable Crossbar
    |      XBR2.5 = reserved, 0
    |      XBR2.4 = reserved, 0
    |      XBR2.3 = reserved, 0
    |      XBR2.2 = reserved, 0
    |      XBR2.1 = reserved, 0
    |      XBR2.0 = LIN0E, 0 = disable LIN
    */
    XBR2 = 0x40;     /* (F) enable: crossbar, weak pullups  */


    BLINK_LED_N = 0;    // Blink LAMP ON
    BLINK_LED_N = 1;    // Blink LAMP ON
    BLINK_LED_N = 0;    // Blink LAMP ON
    BLINK_LED_N = 1;    // Blink LAMP ON

    /*
     |  Setup for internal oscillator for:
     |
     |   Up till now we have been running on internal 24.0Mhz/128 oscillator.
     |   We'll switch to full 24.0mhz mode
     */
    CLKSEL = 0x00;     // (F) stay with internal oscillator
    OSCICN = 0xC7;     // (F) Use Internal Osc / 1  (24.0mhz)
    OSCXCN = 0x00;     // (F) External OSC disabled
    CLKMUL = 0x00;     // (F) Clock multiplier disabled

    /*
     |  Setup Time Based Interrupt using Timer0:
     |    Timer 0 in 16-bit mode 1, runs on clk=sysclk/4
     |    Must overflow every 10msec =>  counts 10msec*sysclk/4 times
     |
     |    reload = 65536-[(24.0E6/4)*10e-3] = 65536-60000 = 5536
     */
    CKCON = 0x09; // (all) Timer1.clk=sysclk, timer0.clk=prescaled_clk=sysclk/4


    TMOD = 0x21;  // (all) Timer1=8-bit autoreload (mode2)
                  // Timer0=16-bit timer (mode1)
    TL0 = TH0 = 0xFF;  // (all) immediate reload
    TR0 = 1;      // TCON.4 (all) start timer 0
    ET0 = 1;      // IE.1 (all) Enable Timer 0 Interrupt


    cfg_init();      // Setup CONFIG[] values

    comm_init();       /* setup UART0 and Timer1 for communcations */


    TBX0 = 1;        /* UART0 & TIMER0 IRQ's sent to BOOT ISR's */

    SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */

    RSTSRC = 0x02;   /* (0) Enable VDD monitor RESET source */


}


/*
|-------------------------------------------------------------------------
|  TIMER0_ISR()  -  Timer 0 interrupt service routine
|
|  This routine is called every 10msec as a result of Timer0 overflow.
|-------------------------------------------------------------------------
*/
void Timer0_ISR (void) interrupt 1
{

    TR0 = 0;    /* TCON.4 (all) stop timer 0 */
    TH0 = HIGHBYTE(5536);  /* (all) 10msec */
    TL0 = LOWBYTE(5536);   /* (all) */
    TR0 = 1;   /* TCON.4 (all) start timer 0 */

    TMR_ISR_BLIP = 1;
    timer++;   /* global tick timer */
    task_flg = 1;  /* time to execute next "task" in main loop */

    TMR_ISR_BLIP = 0;
}

/*
|---------------------------------------
|   DELAY() -  delay 10msec x N
|---------------------------------------
*/
#if 0  // not currently used
void delay(int dly)
{
    int stime;

    stime = timer;
    while(timer - stime < dly){ };
}
#endif


/*
|----------------------------------------------------
|   ERASE_FLASH() - erase application area of FLASH
|----------------------------------------------------
*/
void erase_flash(void)
{
   char xdata* data xdp;             // pointer to xdata space located
                                    // in data space


// Timing Note:
// Each 512 byte page requires approx. 20ms
// For full app size of 58K, that's 115 pages = 2.3 seconds total
//


   EA = 0;                          // disable interrupts

   SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */

   if(lock_key == 0xAA55){
       FLSCL = 0x80;   /* (all) enable FLASH one-shot */
       PSCTL = 0x03;   /* (0) PSEE=1, PSWE=1 - enable Erase */


       xdp = APP_BASE;
       while(xdp < APP_MAX_END){  // erase all blocks
           // STAT_LED_N = 1;  
           FLKEY = 0xA5;   /* (all) unlock key #1 */
           FLKEY = 0xF1;   /* (all) unlock key #2 */
           *xdp = 0;       /* MOVX */
           xdp += 0x200;   /* next 512 byte page */
           // STAT_LED_N = 0;  
       }

       PSCTL = 0x00;       // (0) MOVX writes target XRAM
   }
   EA =  1;                // restore interrupt state

   app_found = 0;
   app_crc_ok = 0;
   app_crc = 0;
}



/*
|-------------------------------------------------------------------
|   VERIFY_APP_CRC() -  compute CRC of application code bank
|
|   16-bit CRC is computed on all bytes from APP_BASE to APP_END,
|   not including the CRC bytes at APP_END-1, APP_END.
|
|   Globals Returned:
|     app_crc = calculated crc
|     app_crc_ok = 1 if OK
|
|-------------------------------------------------------------------
*/
BYTE verify_app_crc(void)
{
    BYTE code* cp;              // pointer used for reading FLASH
    BYTE  crc_l;
    BYTE  crc_h;


    // Compute CRC from BASE to END-2
    app_crc = calc_code_crc(APP_BASE, app_end-2);

    cp = app_end-1;
    crc_l = *cp++;
    crc_h = *cp;
    expected_app_crc = BTOW(crc_h, crc_l);

    if((app_crc == expected_app_crc)  /* checksum matches */
      || (expected_app_crc == 0x1234)) {  /* or MAGIC Bypass value */
        app_crc_ok = 1;
        return(1);
    }
    else{
        app_crc_ok = 0;
        return(0);
    }
}

/*
|-------------------------------------------------------------------
|   SET_APP_CRC() -  compute and store APP CRC bytes
|
|   This routine will compute and write the CRC bytes
|   to the last two locations of APP code space.  It assumes
|   that these bytes have not already been written.
|-------------------------------------------------------------------
*/
void set_app_crc(void)
{

    app_crc = calc_code_crc(APP_BASE, app_end-2);

    // write 2 checksum bytes
    flash_write(app_end-1, app_crc & 0xFF);
    flash_write(app_end, app_crc>>8);

}


/*
|-------------------------------------------------------------------
|   CALC_CODE_CRC() -  compute CRC of code block
|
|   16-bit CRC is computed on all bytes in specified range.
|   Uses CCITT 0x1021 poly
|
|-------------------------------------------------------------------
*/
WORD calc_code_crc(WORD base, WORD end)
{
    BYTE code* cp;              // pointer used for reading FLASH

    cp = base;

    comm_crc = 0;
    while(cp <= end){
        calc_crc(*cp);    // add each code byte to CRC calc
        cp++;
    }

    return(comm_crc);
}

/*
|-------------------------------------------------------------------
|   CHK_APP()  -  check for erased FLASH
|-------------------------------------------------------------------
*/
BYTE chk_app(void)
{
    BYTE code* cp;              // pointer used for reading FLASH

    // If first 3 bytes of FLASH are erased, then assume no app.
    cp = APP_BASE;
    if( (*cp++ != 0xFF) || (*cp++ != 0xFF) || (*cp != 0xFF) ){
        // Determine APP size
        cp = APP_SIZ_LOC;  // location of size codes
        if(*cp++ == 0xA5){  // ID byte
            app_size = *cp;   // # of 512 byte blocks
            if(app_size <= APP_SIZ_MAX){
                app_end = (APP_BASE-1) + ((WORD)app_size * 512);
                app_found = 1;
                return(1);  /* code found */
            }
        }
    }
    // all other conditions exit with no APP
    app_found = 0;
    app_crc_ok = 0;
    app_size = 0;
    app_end = 0;
    return(0);  /* No code found */
}


/*
|-------------------------------------------------------------------
|   RUN_APP() - launch application code
|-------------------------------------------------------------------
*/
void run_app(void)
{
    void (*app)();                // function pointer declaration

#if ENB_VMON_FIX
    VDM0CN = 0x80;    /* VDMEN = 1, VDMLVL=0 Vrst-low=1.75V  */
#endif

    IE = 0x00;         /* (all) EA = 0, UART0=off, TIMER0=off */
    TBX0 = 0;          /* SCON.3 (all) IRQ's redirected to APP */
    app = APP_BASE;    /* Where to jump..  */
    app();             /* see ya!!! */
}




/*
|-------------------------------------------------------------------
|   FLASH_WRITE()  - write BYTE to FLASH memory
|-------------------------------------------------------------------
*/
void flash_write(WORD addr, BYTE val)
{
    BYTE xdata* data xdp;                  // pointer used for writing FLASH

    /* ignore any writes outside APP area */
    if((addr < APP_BASE) || (addr > APP_MAX_END))
        return;

    xdp = (BYTE xdata*) addr;         // initialize the write pointer

    EA = 0;                             // disable interrupts (precautionary)

    SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */

    if(lock_key == 0xAA55){

        FLSCL  = 0x80;                  // (all) enable FLASH one-shot
        PSCTL  = 0x01;                  // (0) MOVX writes to FLASH (instead of XRAM)

        FLKEY = 0xA5;   /* (all) unlock key #1 */
        FLKEY = 0xF1;   /* (all) unlock key #2 */
        // write the data byte into FLASH
        *xdp = val;

        PSCTL = 0x00;                   // (0) MOVX writes target XRAM
    }
    EA = 1;                             // restore interrupts to previous state

}


/*
|-------------------------------------------------------------------
|   FLASH_READ()  -  return FLASH memory data
|-------------------------------------------------------------------
*/
BYTE flash_read(WORD addr)
{
    return(*((BYTE code *)addr));
}




/*
|-------------------------------------------------------------------
|   VERIFY_BOOT_CRC() -  Verify BOOT code bank CRC is valid
|
|   CRC is computed on all bytes from BOOT_BASE to BOOT_END,
|   not including the checksum bytes at BOOT_END-1, BOOT_END.
|
|   Globals Returned:
|     boot_crc = calculatd crc
|     boot_crc_ok = 1 if OK
|-------------------------------------------------------------------
*/
BYTE verify_boot_crc(void)
{
    BYTE code* cp;              // pointer used for reading FLASH
    BYTE  crc_l;
    BYTE  crc_h;


    // Compute CRC from BASE to END-2
    boot_crc = calc_code_crc(BOOT_BASE, BOOT_END-2);

    cp = BOOT_END-1;
    crc_l = *cp++;
    crc_h = *cp;
    expected_boot_crc = BTOW(crc_h, crc_l);

#if SKIP_BOOT_CRC   // skip CRC check during debugging...
    return(0);
#else
    if((boot_crc == expected_boot_crc) /* checksum matches */
      || (expected_boot_crc == 0x1234)) {  /* or MAGIC Bypass value */

        boot_crc_ok = 1;
        return(1);
    }
    else{
        boot_crc_ok = 0;
        return(0);
    }
#endif

}


/*
|-------------------------------------------------------------------
|   SET_BOOT_CRC() -  compute and store BOOT CRC bytes
|
|   This routine will compute and write the CRC bytes
|   to the last two locations of BOOT code space.  It assumes
|   that these bytes have not already been written.
|-------------------------------------------------------------------
*/
void set_boot_crc(void)
{
    WORD crc;
    BYTE xdata* data xdp;                  // pointer used for writing FLASH

    crc = calc_code_crc(BOOT_BASE, BOOT_END-2);

    // write 2 checksum bytes
    // (Note cannot use FLASH_WRITE() because its outside APP area )
    EA = 0;                             // disable interrupts (precautionary)

    SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */

    if(lock_key == 0xAA55){


        xdp = (BYTE xdata*) BOOT_END-1;         // initialize the write pointer
        FLSCL  = 0x80;                      // (all) enable FLASH one-shot
        PSCTL  = 0x01;                      // (0) MOVX writes to FLASH (instead of XRAM)
        FLKEY = 0xA5;                       // (all) unlock key #1
        FLKEY = 0xF1;                       // (all) unlock key #2
        *xdp = crc & 0xFF;
        PSCTL = 0x00;                       // (0) MOVX writes target XRAM

        xdp = (BYTE xdata*) BOOT_END;       // initialize the write pointer
        PSCTL  = 0x01;                      // (0) MOVX writes FLASH
        FLKEY = 0xA5;                       // (all) unlock key #1
        FLKEY = 0xF1;                       // (all) unlock key #2
        *xdp = crc >> 8;
        PSCTL = 0x00;                       // (0) MOVX writes target XRAM
    }
    EA = 1;                             // restore interrupts to previous state


}


/*
|-------------------------------------------------------------------
|    FLASH_UNLOCKED()  -  test if flash is unlocked
|-------------------------------------------------------------------
*/
BYTE flash_unlocked(void)
{

    if(lock_key == 0xAA55){
        return(1);
    }
    else{
        return(0);
    }
}


/*
|-------------------------------------------------------------------
|    FLASH_LOCK()  -  Lock Flash
|-------------------------------------------------------------------
*/
void flash_lock(void)
{
    lock_key = 0;

#if ENB_VMON_FIX
    VDM0CN = 0x80;    /* VDMEN = 1, VDMLVL=0 Vrst-low=1.75V  */
#endif

}


/*
|-------------------------------------------------------------------
|    FLASH_UNLOCK()  -  UnLock Flash
|-------------------------------------------------------------------
*/
void flash_unlock(void)
{
    lock_key = 0xAA55;

#if ENB_VMON_FIX
    VDM0CN = 0xA0;    /* VDMEN = 1, VDMLVL=1 Vrst-high=2.3V  */
#endif

}



/*
|-------------------------------------------------------------------------
|  DO_SW_RESET()  -   execute software reset
|--------------------------------------------------------------------------
*/
void do_sw_reset(void)
{
//    while(tx0_busy){};  /* wait for UART message to send. */
    shut_down();  /* turn everything off */
    EA = 0;

    SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */
    RSTSRC = 0x10;  /* (0) force S/W reset */

}

/*
|-------------------------------------------------------------------------
|  SHUT_DOWN()  -   turn off everything
|
|  This routine will turn off or disable anything needed to ensure
|  a stable condition.  Typically it is used just prior to reset or
|  system shutdown.
|--------------------------------------------------------------------------
*/
void shut_down(void)  /* turn everything off */
{
    // make sure Transciever is disabled
    DE = 0;
    RE_N = 0;    // RX mode

    // Disable Timer 0
    ET0 = 0;      // IE.1 (all) Disable Timer 0 Interrupt
    TR0 = 0;      // TCON.4 (all) stop timer 0
    task_flg = 0;

    LED3_N = 0;    // LED OFF
}

/* end BOOT.C */