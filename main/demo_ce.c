/**
  ******************************************************************************
  * @file    demo_ce.c
  * @brief   Body function to manage card emul mode
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2024 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "demo_ce.h"
#include "utils.h"
#include "rfal_rf.h"
#include "rfal_nfca.h"
#include "rfal_nfcf.h"
/* nfc_conf.h peut ne pas être présent dans cette intégration ESP-IDF.
 * Tentez de l'inclure si disponible, sinon continuez sans. */
#ifndef __has_include
#define __has_include(x) 0
#endif
#if __has_include("nfc_conf.h")
#include "nfc_conf.h"
#endif

/* Définition de l’attribut faible pour GCC/ESP-IDF si absent */
#ifndef __WEAK
#if defined(__GNUC__)
#define __WEAK __attribute__((weak))
#else
#define __WEAK
#endif
#endif


/* Private typedef -----------------------------------------------------------*/

enum States
{
    STATE_IDLE                      = 0,    /*!< Emulated Tag state idle                  */
    STATE_APP_SELECTED              = 1,    /*!< Emulated Tag state application selected  */
    STATE_CC_SELECTED               = 2,    /*!< Emulated Tag state CCFile selected       */
    STATE_FID_SELECTED              = 3,    /*!< Emulated Tag state FileID selected       */
};


/* Private define ------------------------------------------------------------*/


#define NDEF_SIZE           256       /*!< Max NDEF size emulated. Range: 0005h - 7FFFh    */
#define T4T_CLA_00          0x00      /*!< CLA value for type 4 command                    */
#define T4T_INS_SELECT      0xA4      /*!< INS value for select command                    */
#define T4T_INS_READ        0xB0      /*!< INS value for reabbinary command                */
#define T4T_INS_UPDATE      0xD6      /*!< INS value for update command                    */
#define FID_CC              0xE103    /*!< File ID number for CCFile                       */
#define FID_NDEF            0x0001    /*!< File ID number for NDEF file                    */
#define T3T_BLOCK_SIZE      0x10      /*!< Block size in Type 3 Tag                        */
/**
  * @}
  */

/* Private macro -------------------------------------------------------------*/
/* Private variables ---------------------------------------------------------*/

static uint8_t        gNfcfNfcid[RFAL_NFCF_NFCID2_LEN];
static uint8_t        ndefFile[NDEF_SIZE];  /*!< Buffer to store NDEF File                 */
static int8_t         nState = STATE_IDLE;  /*!< Type 4 tag emulation status               */
static int32_t        nSelectedIdx = -1;    /*!< current file selected                     */
static int32_t        nFiles = 2;           /*!< Number of file emulated                   */

/**
  * CCLEN : Indicates the size of this CC File <BR>
  * T4T_VNo : Indicates the Mapping Version <BR>
  * MLe high : Max R-APDU size <BR>
  * MLc high : Max C-APDU size <BR>
  * NDEF FCI T: Indicates the NDEF-File_Ctrl_TLV <BR>
  * NDEF FCI L: The length of the V-field <BR>
  * NDEF FCI V1: NDEF File Identifier <BR>
  * NDEF FCI V2: NDEF File size <BR>
  * NDEF FCI V3: NDEF Read AC <BR>
  * NDEF FCI V4: NDEF Write AC <BR>
  */
static uint8_t ccfile[] = {
                            0x00, 0x0F,                                       /* CCLEN      */
                            0x20,                                             /* T4T_VNo    */
                            0x00, 0x7F,                                       /* MLe        */
                            0x00, 0x7F,                                       /* MLc        */
                            0x04,                                             /* T          */
                            0x06,                                             /* L          */
                            (FID_NDEF & 0xFF00) >> 8, (FID_NDEF & 0x00FF),    /* V1         */
                            (NDEF_SIZE & 0xFF00) >> 8, (NDEF_SIZE & 0x00FF),  /* V2         */
                            0x00,                                             /* V3         */
                            0x00                                              /* V4         */
};

static uint32_t pdwFileSize[] = {sizeof(ccfile), NDEF_SIZE};  /*!< Current emulated files size     */

/**
  * NDEF length <BR>
  * NDEF Header: MB,ME,SR,Well known Type <BR>
  * NDEF type length <BR>
  * NDEF payload length <BR>
  * NDEF Type : URI <BR>
  * NDEF URI abreviation field : http://www. <BR>
  * NDEF URI string : google.com <BR>
  */
static const uint8_t ndef_uri[] = { 0x00, 0x0F,                      /* NDEF length                */
                                    0xD1,                            /* NDEF Header                */
                                    0x01,                            /* NDEF type length           */
                                    0x0B,                            /* NDEF payload length        */
                                    0x55,                            /* NDEF Type                  */
                                    0x01,                            /* NDEF URI abreviation field */
                                    0x67, 0x6f, 0x6f, 0x67, 0x6c,    /* NDEF URI string            */
                                    0x65, 0x2e, 0x63, 0x6f, 0x6d    
                                    };

__WEAK const uint8_t *demoNdefFile = ndef_uri;
__WEAK uint32_t demoNdefFileLen = sizeof(ndef_uri);

/**
  * Ver : Indicates the NDEF mapping version <BR>
  * Nbr : Indicates the number of blocks that can be read <BR>
  * Nbw : Indicates the number of blocks that can be written <BR>
  * NmaxB : Indicates the maximum number of blocks available for NDEF data <BR>
  * WriteFlag : Indicates whether a previous NDEF write procedure has finished or not <BR>
  * RWFlag : Indicates data can be updated or not <BR>
  * Ln : Is the size of the actual stored NDEF data in bytes <BR>
  * Checksum : allows the Reader/Writer to check whether the Attribute Data are correct <BR>
  */
static uint8_t InformationBlock[] = { 0x10,                                             /* Ver        */
                                      0x08,                                             /* Nbr        */
                                      0x08,                                             /* Nbw        */
                                      0x00, 0x0F,                                       /* NmaxB      */
                                      0x00, 0x00, 0x00, 0x00,                           /* RFU        */
                                      0x00,                                             /* WriteFlag  */
                                      0x01,                                             /* RWFlag     */
                                      0x00, 0x00, 0x15,                                 /* Ln         */
                                      0x00, 0x45                                        /* Checksum   */
                                      };

/* Private function prototypes -----------------------------------------------*/

/* Private functions ---------------------------------------------------------*/


/**
  *****************************************************************************
  * @brief  Compare 2 commands supplied in parameters
  *
  * @param[in]  cmd : pointer to the received command.
  * @param[in]  find : pointer to the avalaible command.
  * @param[in]  len : length of the available command.
  *
  * @retval True : Same command.
  * @retval False : Different command.
  *****************************************************************************
  */
static bool cmdCompare(uint8_t *cmd, uint8_t *find, uint16_t len)
{
  for(int i = 0; i < 20; i++)
  {
    if(!memcmp(&cmd[i],find, len))
    {
      return true;
    }
  }
  return false;
}

/**
  *****************************************************************************
  * @brief  Manage the T4T Select answer to the reader
  *
  * @param[in]  cmdData    : pointer to the received command.
  * @param[out] rspData    : pointer to the answer to send.
  *
  * @return Answer size.
  *****************************************************************************
  */
static uint16_t demoCeT4TSelect(uint8_t *cmdData, uint8_t *rspData )
{
  bool success = false;
  /*
   * Cmd: CLA(1) | INS(1) | P1(1) | P2(1) | Lc(1) | Data(n) | [Le(1)]
   * Rsp: [FCI(n)] | SW12
   *
   * Select App by Name NDEF:       00 A4 04 00 07 D2 76 00 00 85 01 01 00
   * Select App by Name NDEF 4 ST:  00 A4 04 00 07 A0 00 00 00 03 00 00 00
   * Select CC FID:                 00 A4 00 0C 02 xx xx
   * Select NDEF FID:               00 A4 00 0C 02 xx xx
   */

  uint8_t aid[] = {0xD2, 0x76, 0x00, 0x00, 0x85, 0x01, 0x01};
  uint8_t fidCC[] = {FID_CC >> 8 , FID_CC & 0xFF};
  uint8_t fidNDEF[] = {FID_NDEF >> 8, FID_NDEF & 0xFF};
  uint8_t selectFileId[] = {0xA4, 0x00, 0x0C, 0x02, 0x00, 0x01 };

  if(cmdCompare( cmdData, aid, sizeof(aid)))
  { /* Select Appli */
      nState = STATE_APP_SELECTED;
      success = true;
  }
  else if((nState >= STATE_APP_SELECTED) && cmdCompare(cmdData, fidCC, sizeof(fidCC)))
  { /* Select CC */
      nState = STATE_CC_SELECTED;
      nSelectedIdx = 0;
      success = true;
  }
  else if((nState >= STATE_APP_SELECTED) && (cmdCompare(cmdData,fidNDEF,sizeof(fidNDEF)) || cmdCompare(cmdData,selectFileId,sizeof(selectFileId))))
  { /* Select NDEF */
      nState = STATE_FID_SELECTED;
      nSelectedIdx = 1;
      success = true;
  }
  else
  {
      nState = STATE_IDLE;
  }

  rspData[0] = (success ? (char)0x90 : 0x6A);
  rspData[1] = (success ? (char)0x00 : 0x82);

  return 2;
}

/**
  *****************************************************************************
  * @brief  Manage the T4T Read answer to the reader
  *
  * @param[in]  cmdData    : pointer to the received command.
  * @param[out] rspData    : pointer to the answer to send.
  * @param[in]  rspDataLen : size of the answer buffer.
  *
  * @return Answer size.
  *****************************************************************************
  */
static uint16_t demoCeT4TRead(uint8_t *cmdData, uint8_t *rspData, uint16_t rspDataLen)
{
  /*
   * Cmd: CLA(1) | INS(1) | P1(1).. offset inside file high | P2(1).. offset inside file high | Le(1).. nBytes to read
   * Rsp: BytesRead | SW12
   */
  unsigned short offset = (cmdData[2] << 8) | cmdData[3];
  unsigned short toRead = cmdData[4];
  uint8_t * ppbMemory;

  if( rspDataLen < 2 )
  {
      platformErrorHandle();  /* Must ensure appropriate buffer */
  }

  /* Any file selected */
  if(nSelectedIdx < 0 || nSelectedIdx >= nFiles)
  {
      rspData[0] = ((char)0x6A);
      rspData[1] = ((char)0x82);
      return 2;
  }

  /* offset + length exceed file size */
  if((unsigned long)(offset + toRead) > pdwFileSize[nSelectedIdx])
  {
      toRead = pdwFileSize[nSelectedIdx] - offset;
  }

  if( rspDataLen < (toRead+2) )
  {
      rspData[0] = ((char)0x6F);
      rspData[1] = ((char)0x00);
      return 2;
  }

  ppbMemory = (nSelectedIdx == 0 ? ccfile : ndefFile);
  /* read data */
  memcpy(rspData, &ppbMemory[offset], toRead);

  rspData[toRead] = ((char)0x90);
  rspData[toRead+1] = ((char)0x00);
  return toRead + 2;
}

/**
  *****************************************************************************
  * @brief  Manage the T4T Update answer to the reader
  *
  * @param[in]  cmdData : pointer to the received command.
  * @param[in]  rspData : pointer to the answer to send.
  *
  * @return Answer size.
  *****************************************************************************
  */
static uint16_t demoCeT4TUpdate(uint8_t *cmdData, uint8_t *rspData)
{
  uint32_t offset = (cmdData[2] << 8) | cmdData[3];
  uint32_t length = cmdData[4];

  if(nSelectedIdx != 1)
  {
    rspData[0] = ((char)0x6A);
    rspData[1] = ((char)0x82);
    return 2;
  }

  if((unsigned long)(offset + length) > pdwFileSize[nSelectedIdx])
  {
    rspData[0] = ((char)0x62);
    rspData[1] = ((char)0x82);
    return 2;
  }

  memcpy((ndefFile + offset), &cmdData[5], length);

  rspData[0] = ((char)0x90);
  rspData[1] = ((char)0x00);
  return 2;
}




/**
  *****************************************************************************
  * @brief  Demo CE Initialize
  *
  * Initializes the demo CE
  *
  * @param[in]  nfcfNfcid : The NFCID to be used in T3T CE.
  *
  * @return None
  *****************************************************************************
  */
void demoCeInit( uint8_t* nfcfNfcid )
{
    if( nfcfNfcid != NULL )
    {
        ST_MEMCPY( gNfcfNfcid, nfcfNfcid, RFAL_NFCF_NFCID2_LEN );
    }

    ST_MEMCPY( ndefFile, (uint8_t *)demoNdefFile, demoNdefFileLen );
    /* Update AIB Ln with actual NDEF length */
    InformationBlock[12] = demoNdefFile[0];
    InformationBlock[13] = demoNdefFile[1];
    uint16_t checksum = 0;
    for (int i = 0; i < 14; i++)
    {
        checksum += InformationBlock[i];
    }
    InformationBlock[14] = checksum >> 8;
    InformationBlock[15] = checksum & 0xFF;
}

/**
  *****************************************************************************
  * @brief  Update the NDEF file content
  *
  * Reloads the NDEF content from the external demoNdefFile buffer.
  * Call this function after modifying the NDEF payload dynamically.
  *
  * @return None
  *****************************************************************************
  */
void demoCeUpdateNdef( void )
{
    if( demoNdefFile == NULL || demoNdefFileLen == 0 )
    {
        return;
    }

    /* Copy the new NDEF content */
    ST_MEMCPY( ndefFile, (uint8_t *)demoNdefFile, demoNdefFileLen );
    
    /* Update AIB Ln with actual NDEF length (first 2 bytes of NDEF file) */
    InformationBlock[12] = demoNdefFile[0];
    InformationBlock[13] = demoNdefFile[1];
    
    /* Recalculate checksum */
    uint16_t checksum = 0;
    for (int i = 0; i < 14; i++)
    {
        checksum += InformationBlock[i];
    }
    InformationBlock[14] = checksum >> 8;
    InformationBlock[15] = checksum & 0xFF;
}

/**
  *****************************************************************************
  * @brief  Demo CE T4T
  *
  * Parses the received command and computes the response to be sent back to
  * the Reader
  *
  * @param[in]  rxData : pointer to the received command.
  * @param[in]  rxDataLen : length of the received command.
  * @param[in]  txBuf : pointer to where the response will be placed.
  * @param[in]  txBufLen : size of txBuf.
  *
  * @return Response size.
  *****************************************************************************
  */
uint16_t demoCeT4T(uint8_t *rxData, uint16_t rxDataLen, uint8_t *txBuf, uint16_t txBufLen )
{
  if( (txBuf == NULL) || (txBufLen < 2) )
  {
    platformErrorHandle();  /* Must ensure appropriate buffer */
  }

  if( (rxData != NULL) && (rxDataLen >= 4) )
  {
      if(rxData[0] == T4T_CLA_00)
      {
          switch(rxData[1])
          {
              case T4T_INS_SELECT:
                  return demoCeT4TSelect(rxData, txBuf);

              case T4T_INS_READ:
                  return demoCeT4TRead(rxData, txBuf, txBufLen);

              case T4T_INS_UPDATE:
                  return demoCeT4TUpdate(rxData, txBuf);

              default:
                  break;
          }
      }
  }

  /* Function not supported ...  */
  txBuf[0] = ((char)0x68);
  txBuf[1] = ((char)0x00);
  return 2;
}




