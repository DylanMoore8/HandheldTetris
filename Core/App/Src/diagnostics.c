#include "stm32f4xx.h"
#include "FreeRTOS.h"
#include "task.h"
#include "cmsis_os.h"
#include "cmsis_os2.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "diagnostics.h"

extern UART_HandleTypeDef huart6;
char diagnosticsPrintBuf[512];

typedef struct
{
    char * name;
    bool (*callback)( char * buf, uint32_t bufLen, uint32_t * strLen );
} DiagnosticsProperty;

static bool abc( char * buf, uint32_t bufLen, uint32_t * strLen )
{
    bool rc = false;
    if( bufLen >= 3 )
    {
        memcpy(buf, "abc", 3);
        *strLen = 3;
        rc = true;
    }
    return rc;
}

DiagnosticsProperty diagProperties[] =
{
    { "Timestamp", (void *)abc },
    { "CPU Utilization", (void *)abc },
    { "ABC", (void *)abc },
    { NULL, NULL }
};

static void printStart()
{
    HAL_UART_Transmit(&huart6, &(uint8_t){ 0xFF }, 1, HAL_MAX_DELAY);
}

/**
 * @brief Gets the diagnostic header.
 * @note This is NOT NUL-terminated
 * 
 * @param buf 
 * @param bufLen 
 * @param strLen 
 * @return true 
 * @return false 
 */
static bool getDiagnosticsHeader( char * buf, uint32_t bufLen, uint32_t * strLen )
{
    DiagnosticsProperty * dp = &diagProperties[0];
    uint32_t stringIndex = 0;

    bool rc = true;

    while( dp->name != NULL && rc )
    {
        char * dpName = dp->name;
        uint32_t dpNameLen = strlen(dpName);

        if( ( stringIndex + dpNameLen + 2 ) < bufLen ) // Current position + this name + "," (+ "\n" possibly)
        {
            memcpy( &buf[stringIndex], dpName, dpNameLen );
            stringIndex += dpNameLen;
            buf[stringIndex] = ',';
            stringIndex += 1;
        }
        else
        {
            rc = false; // Can't fit in buffer
        }

        dp++;
    }

    if( rc )
    {
        buf[stringIndex] = '\n';
        stringIndex += 1;

        *strLen = stringIndex;
    }

    return rc;
}

static bool getDiagnostics( char * buf, uint32_t bufLen, uint32_t * strLen )
{
    DiagnosticsProperty * dp = &diagProperties[0];
    uint32_t stringIndex = 0;
    uint32_t tmpLen;

    bool rc = true;

    while( dp->name != NULL && rc )
    {
        uint32_t spaceLeft = ( bufLen > stringIndex ) ? ( bufLen - stringIndex ) : 0;

        bool cpySuccess = dp->callback( &diagnosticsPrintBuf[stringIndex], spaceLeft, &tmpLen );
        
        if( cpySuccess && (stringIndex + tmpLen + 2 < spaceLeft ) ) // Include space for ',' and possibly '\n'
        {            
            stringIndex += tmpLen; // Subtract the NUL
            buf[stringIndex] = ',';
            stringIndex += 1;
        }
        else
        {
            rc = false;
        }
        
        dp++;
    }

    if( rc )
    {
        buf[stringIndex] = '\n';
        stringIndex += 1;

        *strLen = stringIndex;
    }

    return rc;
}

osThreadId_t diagnosticsTaskHandle;
uint32_t diagnosticsTaskBuffer[ 512 ];
StaticTask_t diagnosticsTaskControlBlock;
const osThreadAttr_t diagnosticsTask_attributes = {
  .name = "diagnosticsTask",
  .cb_mem = &diagnosticsTaskControlBlock,
  .cb_size = sizeof(diagnosticsTaskControlBlock),
  .stack_mem = &diagnosticsTaskBuffer[0],
  .stack_size = sizeof(diagnosticsTaskBuffer),
  .priority = (osPriority_t) osPriorityHigh,
};

void diagnosticsTask( void *argument )
{
    uint32_t tmp_len;
    uint32_t tick = osKernelGetTickCount();

    //printStart();
    //getDiagnosticsHeader( diagnosticsPrintBuf, sizeof(diagnosticsPrintBuf), &tmp_len );
    //HAL_UART_Transmit(&huart6, (uint8_t *)diagnosticsPrintBuf, tmp_len, HAL_MAX_DELAY);

    while(1)
    {
        //getDiagnostics( diagnosticsPrintBuf, sizeof(diagnosticsPrintBuf), &tmp_len );
        //HAL_UART_Transmit(&huart6, (uint8_t *)diagnosticsPrintBuf, tmp_len, HAL_MAX_DELAY);

        vTaskGetRunTimeStats(diagnosticsPrintBuf);
        HAL_UART_Transmit(&huart6, (uint8_t *)"\033[H\033[2J", 7, HAL_MAX_DELAY); // Clear Screen
        HAL_UART_Transmit(&huart6, (uint8_t *)diagnosticsPrintBuf, strlen(diagnosticsPrintBuf), HAL_MAX_DELAY);

        osDelayUntil( tick + DIAG_INTERVAL );
        tick = osKernelGetTickCount();
    }
}

void diagnosticsInit(void)
{
    diagnosticsTaskHandle = osThreadNew(diagnosticsTask, NULL, &diagnosticsTask_attributes);
    
}

