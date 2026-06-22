/*  
|========================================================
|  DIB_CFG.H   -   Configuration Parameter Defines
|========================================================
*/


// *** Global Values ***
// Values defined here are owned by CFG.C module and
// are "extern" to other modules.
//
#ifdef  CFG_C
  #define   _EXTRN_          // inside CFG.C
#else
  #define   _EXTRN_  extern
// all other modules
#endif

//  config[] array holds parameter values which are
//  accessed by various program routines at run time.
//  They are initialized to the values stored in FLASH and
//  can be updated using enter_config() routines.
//
#define  CONFIG_SIZE    128         /* smallest FLASH sector is 512 bytes, be don't need that much */
_EXTRN_  int xdata config[CONFIG_SIZE];
// Define locations of CONFIG[] array



// ID Configuration Block
#define   CFG_ID_BLOCK              0   // Start of ID Block
#define   CFG_DEV_ID                0   // Device ID
#define   CFG_CAPABILITIES          1   // E-Stop Capabilites
#define   CFG_ID_RESV1              2   // Spare ID
#define   CFG_ID_RESV2              3   // Spare ID
#define   CFG_DEV_NAM               4   // Device Name String [0][1]
#define   CFG_DEV_NAM_2             5   // [2][3]
#define   CFG_DEV_NAM_4             6   // [4][5]
#define   CFG_DEV_NAM_6             7   // [6][7]
#define   CFG_DEV_NAM_8             8   // [8][9]
#define   CFG_DEV_NAM_10            9   // [10][11]
#define   CFG_DEV_NAM_12           10   // [12][13]
#define   CFG_DEV_NAM_14           11   // [14][15]
#define   CFG_DEV_NAM_16           12   // [16][17]
#define   CFG_DEV_NAM_18           13   // [18][19]
#define   CFG_ID_CRC               14   // CRC for ID Block

#define   CFG_COMM_TMOUT           15   // Comm Timeout (msec)

#define   CFG_BAUD_DIV             64   // Baud Divisor

/* rest are spare till end */


#define   CFG_VERS                126   // CFG Default Version # 
#define   CFG_SERNO               127   // Unit Serial Number 




//
//  Define an array in CODE space, starting at loc. 0xF800.
//  This is the last available FLASH 512 byte block available,
//  which is used here for nv data.
//
//  Note: Last usable CODE memory is 0xF7FF.
//
//  It can then be read as a simple array:
//     val = cfg_dat_rd[i];
//  or written
//     cfg_dat_wr[i] = val;
//
//  Note special bits in PSCTL reg must be enabled for
//  access to be allowed.  When enabled, reads
//  are from CODE memory.  When enabled writes are to
//  XDATA memory.
//
//  Note: Page from 0xFA00-FBFF is reserved for the Security LOCK byte
//        and connot be used for normal data or code storage.
//
//  Values can be READ from this sector
#define  cfg_dat_rd ((int code *) 0xF800)
//  Values can be WRITTEN to this sector (PSWE=1) (one byte at a time!)
#define  cfg_dat_wr ((BYTE xdata *) 0xF800)


/*
|   Array of default values for CONFIG[]
|
|   This values are to be loaded into the config[] array once
|   when system is first initialized.
|
|   Unused locations are 0xFFFF to avoid extra FLASH writes.
*/
_EXTRN_ const int code cfg_def[CONFIG_SIZE]
    #ifdef CFG_C
     = {

// Device ID Config
/*  CFG_DEV_ID                0   */ 0x3001,
/*  CFG_CAPABILITIES          1   */ 0x0731,
/*  CFG_ID_RESV1              2   */ 0x0,
/*  CFG_ID_RESV2              3   */ 0x0,
/*  CFG_DEV_NAM               4   */ 'G'+'e'*256,
/*  CFG_DEV_NAM_2             5   */ 'n'+'e'*256,
/*  CFG_DEV_NAM_4             6   */ 'r'+'i'*256,
/*  CFG_DEV_NAM_6             7   */ 'c'+' '*256,
/*  CFG_DEV_NAM_8             8   */ 'D'+'e'*256,
/*  CFG_DEV_NAM_10            9   */ 'v'+'i'*256,

/*  CFG_DEV_NAM_12           10   */ 'c'+'e'*256,
/*  CFG_DEV_NAM_14           11   */   0,
/*  CFG_DEV_NAM_16           12   */   0,
/*  CFG_DEV_NAM_18           13   */   0,
/*  CFG_ID_CRC               14   */ 0x0,


/*  CFG_COMM_TMOUT           15   */  50,
/*                           16   */ 0x0,
/*                           17   */ 0x0,
/*                           18   */ 0x0,
/*                           19   */ 0x0,

/*                           20   */ 0x0,
/*                           21   */ 0x0,
/*                           22   */ 0x0,
/*                           23   */ 0x0,
/*                           24   */ 0x0,
/*                           25   */ 0x0,
/*                           26   */ 0x0,
/*                           27   */ 0x0,
/*                           28   */ 0x0,
/*                           29   */ 0x0,

/*                           30   */ 0x0,
/*                           31   */ 0x0,
/*                           32   */ 0x0,
/*                           33   */ 0x0,
/*                           34   */ 0x0,
/*                           35   */ 0x0,
/*                           36   */ 0x0,
/*                           37   */ 0x0,
/*                           38   */ 0x0,
/*                           39   */ 0x0,

/*                           40   */ 0x0,
/*                           41   */ 0x0,
/*                           42   */ 0x0,
/*                           43   */ 0x0,
/*                           44   */ 0x0,
/*                           45   */ 0x0,
/*                           46   */ 0x0,
/*                           47   */ 0x0,
/*                           48   */ 0x0,
/*                           49   */ 0x0,

/*                           50   */ 0x0,
/*                           51   */ 0x0,
/*                           52   */ 0x0,
/*                           53   */ 0x0,
/*                           54   */ 0x0,
/*                           55   */ 0x0,
/*                           56   */ 0x0,
/*                           57   */ 0x0,
/*                           58   */ 0x0,
/*                           59   */ 0x0,

/*                           60   */ 0x0,
/*                           61   */ 0x0,
/*                           62   */ 0x0,
/*                           63   */ 0x0,

/* CFG_BAUD_DIV              64   */  24,

/*                           65   */ 0x0,
/*                           66   */ 0x0,
/*                           67   */ 0x0,
/*                           68   */ 0x0,
/*                           69   */ 0x0,

/*                           70   */ 0x0,
/*                           71   */ 0x0,
/*                           72   */ 0x0,
/*                           73   */ 0x0,
/*                           74   */ 0x0,
/*                           75   */ 0x0,
/*                           76   */ 0x0,
/*                           77   */ 0x0,
/*                           78   */ 0x0,
/*                           79   */ 0x0,

/*                           80   */ 0x0,
/*                           81   */ 0x0,
/*                           82   */ 0x0,
/*                           83   */ 0x0,
/*                           84   */ 0x0,
/*                           85   */ 0x0,
/*                           86   */ 0x0,
/*                           87   */ 0x0,
/*                           88   */ 0x0,
/*                           89   */ 0x0,

/*                           90   */ 0x0,
/*                           91   */ 0x0,
/*                           92   */ 0x0,
/*                           93   */ 0x0,
/*                           94   */ 0x0,
/*                           95   */ 0x0,
/*                           96   */ 0x0,
/*                           97   */ 0x0,
/*                           98   */ 0x0,
/*                           99   */ 0x0,

/*                          100   */ 0x0,
/*                          101   */ 0x0,
/*                          102   */ 0x0,
/*                          103   */ 0x0,
/*                          104   */ 0x0,
/*                          105   */ 0x0,
/*                          106   */ 0x0,
/*                          107   */ 0x0,
/*                          108   */ 0x0,
/*                          109   */ 0x0,

/*                          110   */ 0x0,
/*                          111   */ 0x0,
/*                          112   */ 0x0,
/*                          113   */ 0x0,
/*                          114   */ 0x0,
/*                          115   */ 0x0,
/*                          116   */ 0x0,
/*                          117   */ 0x0,
/*                          118   */ 0x0,
/*                          119   */ 0x0,

/*                          120   */ 0x0,
/*                          121   */ 0x0,
/*                          122   */ 0x0,
/*                          123   */ 0x0,
/*                          124   */ 0x0,
/*                          125   */ 0x0,

/*   CFG_VERS                126   */ 1,        // CFG Default Version # 
/*   CFG_SERNO               127   */ 0         // Unit Serial Number 

}
#endif
;

// *** function prototypes ***
void cfg_save(void);
void cfg_init(void);
void cfg_load_def(void);
WORD cfg_calc_crc(BYTE start, BYTE end);


#undef  _EXTRN_

/* end CFG.H */


