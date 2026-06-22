/*  DIB_COMM.H   -  include file for COMM.C  */



//  *** Global Values ***
//  These values are owned by COMM.C module and
//  are "extern" to other modules.
//
#ifdef COMM_C
  #define  _EXTRN_            // inside UART.C module
#else
  #define  _EXTRN_  extern    // all other modules
#endif

#define  COMM_USE_CRC     1     // 0=use Checksums, 1=use CRCs

#define PROTOCOL_VERSION  1     // RS485 Protocol compatibility Version

#define  DIB_TX_SIZ     64
_EXTRN_ BYTE xdata comm_tx_msg[DIB_TX_SIZ];
  #define  TX_STRT_0     0
  #define  TX_TYPE_1     1
  #define  TX_DLEN_2     2
  #define  TX_DATA_3     3

#define  DIB_RX_SIZ     64
_EXTRN_ BYTE xdata comm_rx_msg[DIB_RX_SIZ];
  #define  RX_STRT_0     0
  #define  RX_TYPE_1     1
  #define  RX_DLEN_2     2
  #define  RX_DATA_3     3

#define  DIB_ENQ_05    0x05    // StartByte for Response Messages
#define  DIB_SOH_01    0x01    // StartByte for Command Messages

// Commands Supported by Boot Loader
#define  DIB_PING_CMD      0x00  // Ping Command
#define  DIB_PONG_RSP      0x01  // Pong Response
#define  DIB_GETID_CMD     0x02  // Get Device ID command
#define  DIB_ID_RSP        0x03  // Device ID Response
#define  DIB_GETSTAT_CMD   0x04  // Generic Get status command
#define  DIB_RESET_CMD     0x06  // Reset device command
#define  DIB_RESET_RSP     0x07  // Reset Ack Response
#define  DIB_GETNAME_CMD   0x08  // Get Name cmd
#define  DIB_GETNAME_RSP   0x09  // Get Name response
#define  DIB_BOOTSTAT_CMD  0x10  // Generic Get status command
#define  DIB_BOOTSTAT_RSP  0x11  // HP Boot Status Response
#define  DIB_FERASE_CMD    0x12  // Flash Erase commnad
#define  DIB_FERASE_RSP    0x13  // Flash Erase ACK response
#define  DIB_CKCRC_CMD     0x14  // Verify CRC cmd
#define  DIB_CKCRC_RSP     0x15  // Verify CRC response
#define  DIB_FRD_CMD       0x16  // Flash Read command
#define  DIB_FRD_RSP       0x17  // Flash Read Response
#define  DIB_FWR_CMD       0x18  // Flash Write command
#define  DIB_FWR_RSP       0x19  // Flash Write response
#define  DIB_SETCRC_CMD    0x1A  // Set Flash CRC cmd
#define  DIB_SETCRC_RSP    0x1B  // Set Flash CRC rsp
#define  DIB_RUNAPP_CMD    0x1C  // Run App cmd
#define  DIB_RUNAPP_RSP    0x1D  // Run App rsp
#define  DIB_UNLOCK_CMD    0x1E  // Lock/Unlock Flash commands
#define  DIB_UNLOCK_RSP    0x1F  // Lock/Unlock response
#define  DIB_NVRD_CMD      0x20  // NV Read cmd
#define  DIB_NVRD_RSP      0x21  // NV Read response
#define  DIB_NVWR_CMD      0x22  // NV Write cmd
#define  DIB_NVWR_RSP      0x23  // NV Write response
#define  DIB_NVDEF_CMD     0x24  // NV Load Defaults cmd
#define  DIB_NVDEF_RSP     0x25  // NV Load Defaults response


_EXTRN_ BYTE comm_rx_cnt;   // RX byte counter
_EXTRN_ BYTE comm_rx_size;  // expected size of RX msg
_EXTRN_ bit  comm_rx_rdy;   // 1=message received, ready to process
_EXTRN_ bit  comm_tx_busy;  // 1=char is being sent
_EXTRN_ WORD comm_crc;      // running CRC calc for comm msgs


//  *** Function Prototypes ***
void comm_init(void);
void comm_update(void);
char comm_tx(char c);
void comm_send_rsp(BYTE hp_rsp, BYTE siz);
void calc_crc(BYTE val);


#undef _EXTRN_
