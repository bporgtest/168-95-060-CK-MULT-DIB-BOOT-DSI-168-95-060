/*  DIB_COMM.C
|=========================================================================
|
|  DIB_COMM.C  - DIB COMM routines
|
|  Routines to handle Serial communications with the Controller
|  using UART0 of SiLabs 8051C501.
|
|  These publice routines are included:
|   COMM_INIT()  -  initialize HandPiece Comm link
|   COMM_UPDATE()  -   look for and process commands from Master Controller
|   COMM_SEND_RSP()  -  Send a response message to Master
|
|  These local routines are included:
|   COMM_TX() - send char to Hand Piece
|   COMM_UART0_ISR()  -   UART interrupt service routine
|
|
|
|  Created:  10/04/06  S. Taylor
|=========================================================================
*/

#include <string.h>      // strcpy
#include "compiler_defs.h"    // Compiler macros
#include "C8051F500_defs.h"   // Register Defines

#include "dib_boot.h"
#define COMM_C
#include "dib_comm.h"     // global defines
#undef  COMM_C
#include "dib_cfg.h"      // Config routines


/*
|-------------------------------------------------------------------------
|   COMM_INIT()  -  initialize HandPiece Comm link
|
|   Init UART0
|   Init TIMER1 for baudclock
|
|--------------------------------------------------------------------------
*/
void comm_init(void)
{
    WORD baud_reload;

    /* Setup UART0
     |  Format:  8N1
     |  Use dedicated Baud Rate Generator:
     |  for: 115200 baud
     |     Reload = 65536-(sysclk/2*baud)=65536-(24.0E6/2/115200)=65536-104.16=65432
     |  for: 250000 baud
     |     Reload = 65536-(sysclk/2*baud)=65536-(24.0E6/2/250000)=65536-48.0=65488
     |  for: 500000 baud
     |     Reload = 65536-(sysclk/2*baud)=65536-(24.0E6/2/500000)=65536-24.0=65512
     |
     */
#if 0
    baud_reload = -((WORD)config[CFG_BAUD_DIV]);
#else  // for bootloader
    baud_reload = -(24);   // hard code to 500K baud
#endif

    SFRPAGE = CONFIG_PAGE;        //Port SFR's on Configuration page (0F)
    SBRLH0 = HIGHBYTE(baud_reload);  // (0F)
    SBRLL0 = LOWBYTE(baud_reload);
    SBCON0 = 0x43;   // (0F) Enable, prescale = 1


    /*
     |  Use Timer 1 for delay timing with same rate as baud
     |  (provides time delay between RX and TX)
     |  
     |  Timer1 CLK = SYSCLK = 24.0E6
     |  for: 115200 baud
     |     Reload = 256-(sysclk/2*baud)=256-(24.0E6/2/115200)=256-104.16=152
     |  for: 250000 baud
     |     Reload = 256-(sysclk/2*baud)=256-(24.0E6/2/250000)=256-48.0=208
     |  for: 500000 baud
     |     Reload = 256-(sysclk/2*baud)=256-(24.0E6/2/500000)=256-24.0=232
    */
    CKCON |= 0x08;   // (all) Timer1.clk=sysclk, timer0.clk=unchanged
//    TH1 = 232;       // 500000 baud
    TH1 = 208;       // (all) 250000 baud

    TMOD = (TMOD & 0x0F) | 0x20;  // (all) Timer1=8-bit autoreload (mode2)
    TL1 = 0xFF;      // (all) immediate reload
    TR1 = 1;         // (all) go


    SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */
    SCON0 = 0x10;    // (all) mode 0: 8-bit UART, RX enabled, TB81=0 (ISR vector to APP, see bootloader)
    SMOD0 = 0x0C;    // (0) No parity, 8-bits, 1-stop

    TI0 = 0;         // SCON.0 (all) ready to send
    RI0 = 0;         // SCON.1 (all) none received
    comm_rx_cnt = 0;   // RX byte counter
    comm_rx_size = 0;  // expected size of RX msg
    comm_rx_rdy = 0;   // not ready
    PS0 = 0;         // IP.4 (all) low priority interrupt
    ES0 = 1;         // IE.4 (all) enable UART0 interrupts (RX & TX)

    // set Transceiver to RX mode
    DE = 0;
    RE_N = 0;        // RX mode


}


/*
|-------------------------------------------------------------------------
|  COMM_UPDATE()  -   look for and process commands from Master Controller
|
|  This routine is called each pass through the main loop.  It will
|  check for newly received command messages from the Master Controller
|  and when found, it will:
|      a)  Decode message
|      b)  Verify integrity (ignore if bad)
|      c)  Verify we are addressed device (else ignore)
|      d)  Execute command
|      e)  Return Response
|
|--------------------------------------------------------------------------
*/
void comm_update(void)
{
    BYTE len;
    BYTE i;
    BYTE cmd_type;
    WORD addr;
    BYTE n;
    BYTE sel;
    static WORD xdata msg_count = 0;

    if(comm_rx_rdy){   /* has a message been recieved? */
        comm_rx_rdy = 0;
        STAT_LED_N = 0;  // On each COMM cmd

        /* First Verify basic integrity */

        // Process message
        if(comm_rx_msg[RX_STRT_0] != DIB_SOH_01){
            // stat = COMM_BAD_CMD;
            goto cmd_done;
        }

        len = comm_rx_msg[RX_DLEN_2]+5;   // total size of message

        // Verify CRC (checksum)
        comm_crc = 0;
#if COMM_USE_CRC
        for(i=0; i<len-2; i++)
            calc_crc(comm_rx_msg[i]);
#else
        for(i=0; i<len-2; i++)
           comm_crc += comm_rx_msg[i];
#endif

        if((comm_rx_msg[len-2] != LOWBYTE(comm_crc))
           || (comm_rx_msg[len-1] != HIGHBYTE(comm_crc))){
            // stat = COMM_BAD_CRC;
            goto cmd_done;
        }

        cmd_type = comm_rx_msg[RX_TYPE_1];

        // Now decode commands
        switch(cmd_type){
            case DIB_PING_CMD:
               comm_send_rsp(DIB_PONG_RSP, 0);
               break;

            case DIB_GETID_CMD:
               comm_tx_msg[TX_DATA_3+0] = LOWBYTE(config[CFG_DEV_ID]);
               comm_tx_msg[TX_DATA_3+1] = HIGHBYTE(config[CFG_DEV_ID]);
               comm_tx_msg[TX_DATA_3+2] = LOWBYTE(config[CFG_SERNO]);
               comm_tx_msg[TX_DATA_3+3] = HIGHBYTE(config[CFG_SERNO]);
               comm_tx_msg[TX_DATA_3+4] = Boot_Version_Minor;
               comm_tx_msg[TX_DATA_3+5] = Boot_Version_Major;
               comm_tx_msg[TX_DATA_3+6] = Boot_Version_Day;
               comm_tx_msg[TX_DATA_3+7] = Boot_Version_Month;
               comm_tx_msg[TX_DATA_3+8] = Boot_Version_Year;
               comm_tx_msg[TX_DATA_3+9] = 1;   // Boot Mode
               comm_tx_msg[TX_DATA_3+10] = *BootVersMinor;
               comm_tx_msg[TX_DATA_3+11] = *BootVersMajor;
               comm_tx_msg[TX_DATA_3+12] = PROTOCOL_VERSION;
               comm_send_rsp(DIB_ID_RSP, 13);
               msg_count++;
               break;


            case DIB_GETSTAT_CMD:   // General Status
            case DIB_BOOTSTAT_CMD:  // Boot specific Status
               i = 0;
               if(boot_crc_ok)
                   i += 0x01;    // Boot CRC is Valid
               if(app_crc_ok)
                   i += 0x02;    // App CRC is valid
               if(app_found)
                   i += 0x04;    // App Detected
               if(flash_unlocked())
                   i += 0x08;    // 1=unlocked
               comm_tx_msg[TX_DATA_3+0] = i;
               comm_tx_msg[TX_DATA_3+1] = dipsw;
               EA = 0;
               comm_tx_msg[TX_DATA_3+2] = LOWBYTE(timer);  // 1msec timer
               comm_tx_msg[TX_DATA_3+3] = HIGHBYTE(timer);
               EA = 1;
               comm_tx_msg[TX_DATA_3+4] = LOWBYTE(app_end);
               comm_tx_msg[TX_DATA_3+5] = HIGHBYTE(app_end);
               comm_tx_msg[TX_DATA_3+6] = app_size;
               comm_tx_msg[TX_DATA_3+7] = 0;
               comm_tx_msg[TX_DATA_3+8] = 0;
               comm_tx_msg[TX_DATA_3+9] = 0;
               comm_send_rsp(DIB_BOOTSTAT_RSP, 10);
               msg_count++;
               break;

            case DIB_RESET_CMD:
               // Cmd must include magic key - else don't reset
               if( (comm_rx_msg[RX_DATA_3+0] == 0x55)
                 && (comm_rx_msg[RX_DATA_3+1] == 0xAA)
                 && (comm_rx_msg[RX_DLEN_2] >= 2) ){
                   comm_tx_msg[TX_DATA_3+0] = 0x00;  // OK
                   sw_rst_flg = 1;  // request reset from main loop
               }
               else {
                   comm_tx_msg[TX_DATA_3+0] = 0x01;  // Bad Key error
               }
               comm_send_rsp(DIB_RESET_RSP, 1);
               break;

            case DIB_GETNAME_CMD:
               // Copy Name String (up to 20 chars)
               for(i=0; i<20; i++){
                   comm_tx_msg[TX_DATA_3+i] = DevName[i];
                   if(DevName[i] == 0)
                       break;
               }
               comm_send_rsp(DIB_GETNAME_RSP, i+1);
               break;

            case DIB_FERASE_CMD:
               if( (comm_rx_msg[RX_DATA_3+0] == 0x55)
                 && (comm_rx_msg[RX_DATA_3+1] == 0xAA)
                 && (comm_rx_msg[RX_DLEN_2] >= 2) ){
                   if(flash_unlocked()){
                       erase_flash();
                       comm_tx_msg[TX_DATA_3+0] = 0x00;   // Success
                   }
                   else {
                       comm_tx_msg[TX_DATA_3+0] = 0x01;   // not unlocked
                   }
               }
               else{
                   comm_tx_msg[TX_DATA_3+0] = 0x02;   // bad key
               }
               comm_send_rsp(DIB_FERASE_RSP, 1);
               break;

            case DIB_CKCRC_CMD:
               // report if CRCs are valid
               i = 0;
               verify_boot_crc();
               if((expected_boot_crc != 0x1234)  // bypassed
                 && (boot_crc_ok))
                   i |= 0x01;    // Boot CRC is Valid
               chk_app();    // Note: chk_app before crc to set size
               if(app_found) {
                   i |= 0x04;    // App Detected
                   verify_app_crc();
                   if(app_crc_ok)
                       i |= 0x02;    // App CRC is valid
               }
               if(flash_unlocked())
                   i |= 0x08;    // 1=unlocked
               comm_tx_msg[TX_DATA_3+0] = i;
               comm_tx_msg[TX_DATA_3+1] = LOWBYTE(boot_crc);
               comm_tx_msg[TX_DATA_3+2] = HIGHBYTE(boot_crc);
               comm_tx_msg[TX_DATA_3+3] = LOWBYTE(expected_boot_crc);
               comm_tx_msg[TX_DATA_3+4] = HIGHBYTE(expected_boot_crc);
               comm_tx_msg[TX_DATA_3+5] = LOWBYTE(app_crc);
               comm_tx_msg[TX_DATA_3+6] = HIGHBYTE(app_crc);
               comm_tx_msg[TX_DATA_3+7] = LOWBYTE(expected_app_crc);
               comm_tx_msg[TX_DATA_3+8] = HIGHBYTE(expected_app_crc);
               comm_send_rsp(DIB_CKCRC_RSP, 9);
               break;

            case DIB_FRD_CMD:  // Read Flash Data
               if(comm_rx_msg[RX_DLEN_2] >= 3) {
                   addr = BTOW(comm_rx_msg[RX_DATA_3+1], comm_rx_msg[RX_DATA_3+0]);  // starting addr
                   len = comm_rx_msg[RX_DATA_3+2];   // number of BYTES to read
                   if(len > DIB_TX_SIZ-7)
                       len = DIB_TX_SIZ-7;
                   comm_tx_msg[TX_DATA_3+0] = LOWBYTE(addr);
                   comm_tx_msg[TX_DATA_3+1] = HIGHBYTE(addr);
                   for(i=0; i<len; i++)
                       comm_tx_msg[TX_DATA_3+2+i] = flash_read(addr++);
                   comm_send_rsp(DIB_FRD_RSP, len+2);
               }
               break;

            case DIB_FWR_CMD:  // write flash data
               if(flash_unlocked()){
                   if(comm_rx_msg[RX_DLEN_2] >= 2) {
                       comm_tx_msg[TX_DATA_3+0] = 0;   // assume success
                       addr = BTOW(comm_rx_msg[RX_DATA_3+1], comm_rx_msg[RX_DATA_3+0]);  // starting addr
                       len = comm_rx_msg[RX_DLEN_2]-2;   // number of BYTES to write
                       if(len > DIB_RX_SIZ-7)
                           len = DIB_RX_SIZ-7;
                       for(i=0; i<len; i++){
                           flash_write(addr, comm_rx_msg[RX_DATA_3+2+i]);
                           // read back and verify
                           if(flash_read(addr) != comm_rx_msg[RX_DATA_3+2+i])
                               comm_tx_msg[TX_DATA_3+0] = 2;   // Verify Fail
                           addr++;
                       }
                       comm_send_rsp(DIB_FWR_RSP, 1);
                   }
               }
               else {
                   comm_tx_msg[TX_DATA_3+0] = 0x01;   // not unlocked
                   comm_send_rsp(DIB_FWR_RSP, 1);
               }
               break;

            case DIB_SETCRC_CMD:
               comm_tx_msg[TX_DATA_3+0] = 0x00;   //  assume success
               comm_tx_msg[TX_DATA_3+1] = 0x00;
               comm_tx_msg[TX_DATA_3+2] = 0x00;
               if( (comm_rx_msg[RX_DATA_3+0] != 0x55)
                 || (comm_rx_msg[RX_DATA_3+1] != 0xAA)
                 || (comm_rx_msg[RX_DLEN_2] < 3) ){
                   comm_tx_msg[TX_DATA_3+0] = 0x02; // FAIL
               }
               else if(flash_unlocked()){
                   if(comm_rx_msg[RX_DATA_3+2] == 0x00){  // App
                       if(chk_app() == 0){
                           comm_tx_msg[TX_DATA_3+0] = 0x04; // No App
                       }
                       else {
                           set_app_crc();
                           verify_app_crc();
                           if(!app_crc_ok)
                               comm_tx_msg[TX_DATA_3+0] = 0x03; // BAD CRC
                       }
                       comm_tx_msg[TX_DATA_3+1] = LOWBYTE(app_crc);
                       comm_tx_msg[TX_DATA_3+2] = HIGHBYTE(app_crc);
                   }
                   else {  // Boot
                       set_boot_crc();
                       verify_boot_crc();
                       if(!boot_crc_ok)
                           comm_tx_msg[TX_DATA_3+0] = 0x03; // FAIL
                       comm_tx_msg[TX_DATA_3+1] = LOWBYTE(boot_crc);
                       comm_tx_msg[TX_DATA_3+2] = HIGHBYTE(boot_crc);
                   }
               }
               else {
                   comm_tx_msg[TX_DATA_3+0] = 0x01;   // not unlocked
               }
               comm_send_rsp(DIB_SETCRC_RSP, 3);
               break;

            case DIB_RUNAPP_CMD:
               if( (comm_rx_msg[RX_DATA_3+0] != 0x55)
                 || (comm_rx_msg[RX_DATA_3+1] != 0xAA)
                 || (comm_rx_msg[RX_DLEN_2] < 2) ){
                   comm_tx_msg[TX_DATA_3+0] = 0x02;   //  Fail - bad key code
               }
               else if(chk_app() == 0){
                   comm_tx_msg[TX_DATA_3+0] = 0x01;   //  Fail - no app found
               }
               else if(verify_app_crc() == 0){
                   comm_tx_msg[TX_DATA_3+0] = 0x03;   //  Fail - bad cksum
               }
               else { // OK to RUN
                   comm_tx_msg[TX_DATA_3+0] = 0x00;   //  success
                   comm_send_rsp(DIB_RUNAPP_RSP, 1);
                   run_app();  // see ya!
               }
               comm_send_rsp(DIB_RUNAPP_RSP, 1);
               break;

            case DIB_UNLOCK_CMD:
               // Cmd must include magic key - else don't reset
               if( (comm_rx_msg[RX_DATA_3+0] == 0x55)
                 && (comm_rx_msg[RX_DATA_3+1] == 0xAA)
                 && (comm_rx_msg[RX_DLEN_2] >= 3) ){
                   if(comm_rx_msg[RX_DATA_3+2] == 1){
                       flash_unlock();
                       comm_tx_msg[TX_DATA_3+0] = 0x01;  // unlocked
                   }
                   else{
                       flash_lock();
                       comm_tx_msg[TX_DATA_3+0] = 0x00;  // locked
                   }
               }
               else {
                   flash_lock();
                   comm_tx_msg[TX_DATA_3+0] = 0x02;  // bad cmd key
               }
               comm_send_rsp(DIB_UNLOCK_RSP, 1);
               break;

            case DIB_NVRD_CMD:
               if (comm_rx_msg[RX_DLEN_2] >= 3){
                   addr = comm_rx_msg[RX_DATA_3+0];    // NV Addr 0..127
                   if(addr > CONFIG_SIZE-1)
                       addr = CONFIG_SIZE-1;
                   if(comm_rx_msg[RX_DATA_3+1])    // 0=config[] 1=cfg_def[]
                       sel = 1;
                   else
                       sel = 0;
                   len = comm_rx_msg[RX_DATA_3+2];  // Number of WORDS to return
                   if(len > (DIB_TX_SIZ-7)/2)  // don't overrun buffer
                      len = (DIB_TX_SIZ-7)/2;

                   comm_tx_msg[TX_DATA_3+0] = addr;
                   comm_tx_msg[TX_DATA_3+1] = sel;
                   n = TX_DATA_3+2;
                   for(i=0; i<len; i++){
                       if(addr > CONFIG_SIZE-1)
                           break;
                       if(sel){
                           comm_tx_msg[n++] = LOWBYTE(cfg_def[addr]);
                           comm_tx_msg[n++] = HIGHBYTE(cfg_def[addr]);
                       }
                       else{
                           comm_tx_msg[n++] = LOWBYTE(config[addr]);
                           comm_tx_msg[n++] = HIGHBYTE(config[addr]);
                       }
                       addr++;
                   }
                   comm_send_rsp(DIB_NVRD_RSP, (i*2)+2);
               }
               break;

            case DIB_NVWR_CMD:
               if( (comm_rx_msg[RX_DATA_3+0] != 0x55)
                 || (comm_rx_msg[RX_DATA_3+1] != 0xAA)
                 || (comm_rx_msg[RX_DLEN_2] < 2) ){
                   comm_tx_msg[TX_DATA_3+0] = 0x01;   //  Fail - bad key code
                   comm_send_rsp(DIB_NVWR_RSP, 1);
               }
               else {
                   addr = comm_rx_msg[RX_DATA_3+2];  // starting addr
                   len = (comm_rx_msg[RX_DLEN_2]-3)/2;   // number of WORDS to write
                   n = RX_DATA_3+3;  // first DATA byte
                   for(i=0; i<len; i++){
                       if(addr > CONFIG_SIZE-1)
                           break;
                       sel = comm_rx_msg[n++];   // LSB
                       config[addr++] = BTOW(comm_rx_msg[n++], sel);
                   }
                   cfg_save();
                   comm_tx_msg[TX_DATA_3+0] = 0;     // success
                   comm_send_rsp(DIB_NVWR_RSP, 1);
               }
               break;


            case DIB_NVDEF_CMD:
               if( (comm_rx_msg[RX_DATA_3+0] != 0x55)
                 || (comm_rx_msg[RX_DATA_3+1] != 0xAA)
                 || (comm_rx_msg[RX_DLEN_2] < 2) ){
                   comm_tx_msg[TX_DATA_3+0] = 0x01;   //  Fail - bad key code
                   comm_send_rsp(DIB_NVDEF_RSP, 1);
               }
               else {
                   cfg_load_def();
                   comm_tx_msg[TX_DATA_3+0] = 0;     // success
                   comm_send_rsp(DIB_NVDEF_RSP, 1);
               }
               break;

            default:
               // Ingore all other command types (no response)
               break;
        }  // end switch(cmd_type)

        STAT_LED_N = 1;  // On each COMM cmd

    }  // endif rx_ready

cmd_done:
    {};
}

/*
|-------------------------------------------------------------------------
|   COMM_SEND_RSP()  -  Send a response message to Master
|
|   This routine will send a response message to the Master.
|
|
|   The Response Message to send must be pass in the global buffer as follows:
|       BYTE comm_tx_msg[DIB_TX_SIZ];
|
|       [0] = StartByte 01H (SOH)
|       [1] = Response Type  (per protocol)
|       [2] = Number of Data Bytes to follow (0..60)
|       [3] = Data Byte #1  (if used)
|       ..
|       [N-2] = Data Byte #x (if used)
|       [N-1] = CRC LSB, low byte of 16-bit CRC
|       [N] = CRC MSB, high byte of 16-bit CRC
|   The StartByte and CRC codes will be added by this routine.
|
|   A success code is returned:
|        DIB_OK = 0 = OK, command was successful
|        {others}
|
|
|--------------------------------------------------------------------------
*/
void comm_send_rsp(BYTE DIB_rsp, BYTE siz)
{
    BYTE i;
    BYTE len;

    STAT_LED_N = 1;  // On each COMM cmd
    STAT_LED_N = 0;  // On each COMM cmd

    comm_tx_msg[0] = 0x05;   // Start Byte ENQ
    comm_tx_msg[1] = DIB_rsp;
    comm_tx_msg[2] = siz;

    // Compute CRC (for now use simple checksum)
    comm_crc = 0;
    len = comm_tx_msg[2] + 5;   // Total number of bytes to send
    if(len > DIB_TX_SIZ)   // make sure we don't overrun buffer
        len = DIB_TX_SIZ;
#if COMM_USE_CRC
    for(i=0; i<len-2; i++)
        calc_crc(comm_tx_msg[i]);
#else  // use simple checksum
    for(i=0; i<len-2; i++){
        comm_crc += comm_tx_msg[i];
    }
#endif

    comm_tx_msg[len-2] = LOWBYTE(comm_crc);
    comm_tx_msg[len-1] = HIGHBYTE(comm_crc);


    // Place Transceiver in TX mode
    RE_N = 1;    // disable RX mode
    DE = 1;      // enable driver

    // Delay one character Time
    UART_BLIP = 1;
    for(i=0; i<21; i++){  // delay 20 1/2 serial bit times...
        TF1 = 0;
        while(!TF1){};
    }
    UART_BLIP = 0;

    // Now Send Message
    for(i=0; i<len; i++){
        comm_tx(comm_tx_msg[i]);
    }

    // Wait for last character to finishing sending
    // then disable TX mode.
    // We have a requirement that the TX enable be released no later than
    // one character time after the last bit is sent.
    // Note:  We must be careful to either not allow interrupts
    //        here which could delay when the TX_ENB is released
    //        (or make sure interrupts are faster than 1 character time).
    while (comm_tx_busy){};    // wait until previous character is sent
    DE = 0;
    RE_N = 0;    // RX mode

}

/*
|-------------------------------------------------------------------------
|  COMM_TX() - send char to Master
|
|  Note:  The RS485 Transceiver must be setup for Transmit mode
|         before coming here.
|--------------------------------------------------------------------------
*/
char comm_tx(char c)  {

    // use simple polled mode
    while(comm_tx_busy){};    // wait until previous character is sent
    comm_tx_busy = 1;         // will be cleared by ISR after sending...
    return (SBUF0 = c);     // (0) Send BYTE
}

/*
|--------------------------------------------------------------------
|   COMM_UART0_ISR()  -   UART0 interrupt service routine
|
|   This routine is executed when a new character is received.
|   Receive messages are stored in a buffer and once the
|   entire message is received, a ready flag is set.
|
|   For TX characters, we do simple busy bit update.   Note we
|   don't really use interrupts for TX, but chip have seperate
|   interrupt enables for RX and TX.
|--------------------------------------------------------------------
*/
void sio0_isr(void) interrupt 4   /* vector at 0x0023 */
{
    BYTE rx_char;

    UART_BLIP = 1;

    // NOTE: ISR automatically sets SFRPAGE = ACTIVE_PAGE;  /* Default SFR page (0) */

    if(RI0) {   // Receive Character Ready
        RI0 = 0;   // (all SCON.0)
        rx_char = SBUF0;   // get character just received
        if(comm_rx_cnt == 0){   /* (0) are we looking for start byte? */
            if(rx_char == DIB_SOH_01){  // Is this correct start byte?
                comm_rx_msg[0] = rx_char;
                comm_rx_size = 5;   // minimum message size
                comm_rx_cnt = 1;
//                V34_BLIP = 1;
            }
            // else ignore character
        }
        else {  // message already started
            comm_rx_msg[comm_rx_cnt] = rx_char;
            comm_rx_cnt++;
            if(comm_rx_cnt == 3){
               comm_rx_size += rx_char;  // add data size to message length
            }
            else if(comm_rx_cnt == comm_rx_size){  // message complete?
                comm_rx_rdy = 1;  // done flag
                comm_rx_cnt = 0;
            }
        }
        OVR0 = 0;  // clear FIFO overrun flag
    }

    // Here after sending character - clear busy flag
    if(TI0){    // SCON.1 (all)
        TI0 = 0;
        comm_tx_busy = 0;
    }

    UART_BLIP = 0;

}


/*
|-------------------------------------------------------------------------
|  CALC_CRC()  -  compute running CRC
|
|  Updates global:
|     WORD hp_crc
|--------------------------------------------------------------------------
*/
void calc_crc(BYTE val)
{
    BYTE i;

    comm_crc = comm_crc ^ ((WORD)val<<8);
    for(i=0; i<8; i++){
        if (comm_crc & 0x8000)
            comm_crc = (comm_crc << 1) ^ 0x1021;
        else
            comm_crc = (comm_crc << 1);
    }
}


/* end comm.c */