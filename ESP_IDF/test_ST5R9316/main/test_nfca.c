/******************************************************************************
  * @attention
  *
  * COPYRIGHT 2016 STMicroelectronics, all rights reserved
  *
  * Unless required by applicable law or agreed to in writing, software
  * distributed under the License is distributed on an "AS IS" BASIS,
  * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied,
  * AND SPECIFICALLY DISCLAIMING THE IMPLIED WARRANTIES OF MERCHANTABILITY,
  * FITNESS FOR A PARTICULAR PURPOSE, AND NON-INFRINGEMENT.
  * See the License for the specific language governing permissions and
  * limitations under the License.
  *
******************************************************************************/
 
 
/*
 *      PROJECT:   ST25R firmware
 *      LANGUAGE:  ISO C99
 */
 
/*  \file exampleRfalNfca.c
 * 
 *  \example exampleRfalNfca.c
 *
 *  \author Gustavo Patricio 
 *
 *  \brief Simple Passive NFCA Poll example
 *  
 *   This example shows how to use the NFC-A module to detect and
 *   determine a NFC-A device
 *   
 */
 
/*
 ******************************************************************************
 * INCLUDES
 ******************************************************************************
 */
 
#include "rfal_utils.h"
#include "rfal_platform.h"
#include "rfal_nfca.h"
 
 
#define EXAMPLE_NFCA_DEVICES     10
 
/*
******************************************************************************
* GLOBAL FUNCTIONS
******************************************************************************
*/

extern void app_main( void )
{
    ReturnCode           err;
    rfalNfcaSensRes      sensRes;
    rfalNfcaSelRes       selRes;
    rfalNfcaListenDevice nfcaDevList[EXAMPLE_NFCA_DEVICES];
    uint8_t              devCnt;
    uint8_t              devIt;
    

    platformInit();
    rfalInitialize();
    
    for(;;)
    {
        rfalFieldOff();                                                                   /* Turn the Field Off */
        platformDelay(500);
        
        rfalNfcaPollerInitialize();                                                       /* Initialize RFAL for NFC-A */
        rfalFieldOnAndStartGT();                                                          /* Turns the Field On and starts GT timer */
        
        /*******************************************************************************/
        /* Perform NFC-A Technology detection                                          */
        err = rfalNfcaPollerTechnologyDetection( RFAL_COMPLIANCE_MODE_NFC, &sensRes ); /* Poll for nearby NFC-A devices */
        if(err == RFAL_ERR_NONE)                                                               /* NFC-A type card found */
        {
            
            /*******************************************************************************/
            /* Perform NFC-A Collision Resolution                                          */
            err = rfalNfcaPollerFullCollisionResolution( RFAL_COMPLIANCE_MODE_NFC, EXAMPLE_NFCA_DEVICES, nfcaDevList, &devCnt );  /* Perform collision avoidance */
            
            if ( (err == RFAL_ERR_NONE) && (devCnt > 0) )
            {
                platformLog("NFC-A device(s) found %d\r\n", devCnt );
                
                devIt = 0;                                                                /* Use the first device on the list */
                
                /*******************************************************************************/
                /* Check if desired device is in Sleep                                         */
                if( nfcaDevList[devIt].isSleep )
                {
                    err = rfalNfcaPollerCheckPresence( RFAL_14443A_SHORTFRAME_CMD_WUPA, &sensRes ); /* Wake up all cards  */
                    if( err != RFAL_ERR_NONE )
                    {
                        continue;
                    }
                    
                    err = rfalNfcaPollerSelect( nfcaDevList[devIt].nfcId1, nfcaDevList[devIt].nfcId1Len, &selRes ); /* Select specific device  */
                    if( err != RFAL_ERR_NONE )
                    {
                        continue;
                    }
                }
                
                /*******************************************************************************/
                /* Perform protocol specific activation                                        */
                switch( nfcaDevList[devIt].type )
                {
                      
                  case RFAL_NFCA_T1T:
 
                        /* No further activation needed for a T1T (RID already performed)*/
                        platformLog("NFC-A T1T device found \r\n");               /* NFC-A T1T device found, NFCID/UID is contained in: t1tRidRes.uid */
                        
                        /* Following communications shall be performed using:
                         *   - Non blocking: rfalStartTransceive() + rfalGetTransceiveState()
                         *   -     Blocking: rfalTransceiveBlockingTx() + rfalTransceiveBlockingRx() or rfalTransceiveBlockingTxRx()    */
                        break;
                        
                        
                  case RFAL_NFCA_T2T:
                      
                        /* No specific activation needed for a T2T */    
                        platformLog("NFC-A T2T device found \r\n");                   /* NFC-A T2T device found, NFCID/UID is contained in: nfcaDev.nfcid */
                        
                        /* Following communications shall be performed using:
                         *   - Non blocking: rfalStartTransceive() + rfalGetTransceiveState()
                         *   -     Blocking: rfalTransceiveBlockingTx() + rfalTransceiveBlockingRx() or rfalTransceiveBlockingTxRx()    */   
                        break;
                      
                      
                  case RFAL_NFCA_T4T:
                                            
                        platformLog("NFC-A T4T (ISO-DEP) device found \r\n");         /* NFC-A T4T device found, NFCID/UID is contained in: nfcaDev.nfcid */
                        
                        /* Activation should continue using rfalIsoDepPollAHandleActivation(), see exampleRfalPoller.c */
                        break;
                      
                      
                  case RFAL_NFCA_T4T_NFCDEP:                                          /* Device supports T4T and NFC-DEP */
                  case RFAL_NFCA_NFCDEP:                                              /* Device supports NFC-DEP */
                      
                        platformLog("NFC-A P2P (NFC-DEP) device found \r\n");         /* NFC-A P2P device found, NFCID/UID is contained in: nfcaDev.nfcid */
                        
                        /* Activation should continue using rfalNfcDepInitiatorHandleActivation(), see exampleRfalPoller.c */
                        break;
                }
                
                rfalNfcaPollerSleep();                                                /* Put device to sleep / HLTA (useless as the field will be turned off anyhow) */
            }
        }
    }
}
    