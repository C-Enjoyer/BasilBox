/*
 * irrigator.c
 *
 *  Created on: 08.12.2026
 *      Author: FloMo
 */

#include <stdbool.h>
#include "irrigator.h"
#include "counter.h"
#include "storage.h"
#include "error.h"


#define _IRRIGATOR_CHECK_INDEX_OR_RETURN(index)						\
    do																	\
    {																	\
        if ((index) >= irrigator_max)									\
        {																\
            error_handle(error_irrigator_invalid_index, error_soft);	\
            return;														\
        }																\
    } while (0)

#define _IRRIGATOR_DEFAULT_SETTINGS																			\
{																												\
    .settings =																									\
    {																											\
        [irrigator_1] = { .milliliters = 0, .time = 0, .timeToFirst = 0, .flowLperS = 0.003688f },				\
		[irrigator_2] = { .milliliters = 0, .time = 0, .timeToFirst = 0, .flowLperS = 0.003688f },				\
    }																											\
}


void _irrigator_restart(void);
void _irrigator_start(void);
void _irrigator_stop(void);
void _irrigator_checkCounterCallbacks(void);
void _irrigator_refreshSettings(void);
void _irrigator_startIntervalCounter(irrigator_index_t index, uint32_t milliseconds);
void _irrigator_intervalCounterCallback(void* context);
void _irrigator_activeCounterCallback(void* context);
void _irrigator_enableOutput(irrigator_index_t index, bool enable);
void _irrigator_irrigate(irrigator_index_t index, uint32_t milliliters);
uint32_t _irrigator_convertToMilliseconds(irrigator_index_t index, uint32_t milliliters);


GPIO_TypeDef* irrigator_gpioPort[irrigator_max] = { [irrigator_1] = IRRIGATION_1_GPIO_Port, [irrigator_2] = IRRIGATION_2_GPIO_Port };
uint16_t irrigator_gpioPin[irrigator_max] = { [irrigator_1] = IRRIGATION_1_Pin, [irrigator_2] = IRRIGATION_2_Pin };

counter_t irrigator_intervalCounter[irrigator_max], irrigator_activeCounter[irrigator_max];
bool irrigator_intervalCounterCallbackPending[irrigator_max] = { false }, irrigator_activeCounterCallbackPending[irrigator_max] = { false };

const irrigator_storageStruct_t irrigator_defaultSettings = _IRRIGATOR_DEFAULT_SETTINGS;
irrigator_storageStruct_t irrigator_settings = _IRRIGATOR_DEFAULT_SETTINGS;


void irrigator_init(void)
{
	_irrigator_restart();
}

void irrigator_mainLoop(void)
{
	_irrigator_checkCounterCallbacks();
}

void irrigator_timer_1ms(void)
{
	for (irrigator_index_t index = 0; index < irrigator_max; index++)
	{
		counter_tick(&(irrigator_intervalCounter[index]));
		counter_tick(&(irrigator_activeCounter[index]));
	}
}

void _irrigator_restart(void)
{
	_irrigator_refreshSettings();
	_irrigator_start();
}

void _irrigator_start(void)
{
	for (irrigator_index_t index = 0; index < irrigator_max; index++)
	{
		if (irrigator_settings.settings[index].timeToFirst == 0)
		{
			irrigator_intervalCounterCallbackPending[index] = true;
		}
		else
		{
			_irrigator_startIntervalCounter(index, irrigator_settings.settings[index].timeToFirst * 1000);
		}
	}
}

void _irrigator_stop(void)
{
	for (irrigator_index_t index = 0; index < irrigator_max; index++)
	{
		counter_stop(&(irrigator_intervalCounter[index]));
		counter_stop(&(irrigator_activeCounter[index]));
		_irrigator_enableOutput(index, false);
	}
}

void _irrigator_checkCounterCallbacks(void)
{
	for (irrigator_index_t index = 0; index < irrigator_max; index++)
	{
		if (irrigator_intervalCounterCallbackPending[index])
		{
			irrigator_intervalCounterCallbackPending[index] = false;

			if (irrigator_settings.settings[index].time != 0 && irrigator_settings.settings[index].milliliters != 0)
			{
				_irrigator_startIntervalCounter(index, irrigator_settings.settings[index].time * 1000);
				_irrigator_irrigate(index, irrigator_settings.settings[index].milliliters);
			}
		}

		if (irrigator_activeCounterCallbackPending[index])
		{
			irrigator_activeCounterCallbackPending[index] = false;

			_irrigator_enableOutput(index, false);
		}
	}
}

void _irrigator_startIntervalCounter(irrigator_index_t index, uint32_t milliseconds)
{
	_IRRIGATOR_CHECK_INDEX_OR_RETURN(index);

	counter_initialize(&(irrigator_intervalCounter[index]));
	counter_setAutoReload(&(irrigator_intervalCounter[index]), false);
	counter_setCallback(&(irrigator_intervalCounter[index]), _irrigator_intervalCounterCallback, (void*)(uintptr_t)index);
	counter_start(&(irrigator_intervalCounter[index]), milliseconds);
}

void _irrigator_intervalCounterCallback(void* context)
{
	irrigator_index_t index = (irrigator_index_t)(uintptr_t)context;
	_IRRIGATOR_CHECK_INDEX_OR_RETURN(index);

	irrigator_intervalCounterCallbackPending[index] = true;
}

void _irrigator_activeCounterCallback(void* context)
{
	irrigator_index_t index = (irrigator_index_t)(uintptr_t)context;
	_IRRIGATOR_CHECK_INDEX_OR_RETURN(index);

	irrigator_activeCounterCallbackPending[index] = true;
}

void _irrigator_enableOutput(irrigator_index_t index, bool enable)
{
	_IRRIGATOR_CHECK_INDEX_OR_RETURN(index);

	HAL_GPIO_WritePin(irrigator_gpioPort[index], irrigator_gpioPin[index], enable ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void _irrigator_irrigate(irrigator_index_t index, uint32_t milliliters)
{
	_IRRIGATOR_CHECK_INDEX_OR_RETURN(index);

	_irrigator_enableOutput(index, true);

	counter_initialize(&(irrigator_activeCounter[index]));
	counter_setAutoReload(&(irrigator_activeCounter[index]), false);
	counter_setCallback(&(irrigator_activeCounter[index]), _irrigator_activeCounterCallback, (void*)(uintptr_t)index);
	counter_start(&(irrigator_activeCounter[index]), _irrigator_convertToMilliseconds(index, milliliters));
}

uint32_t _irrigator_convertToMilliseconds(irrigator_index_t index, uint32_t milliliters)
{
    if ((index) >= irrigator_max)
    {
        error_handle(error_irrigator_invalid_index, error_soft);
        return 0;
    }

    return (uint32_t)((float)milliliters / irrigator_settings.settings[index].flowLperS + 0.5f);
}

void _irrigator_refreshSettings(void)
{
	if (storage_read(storage_irrigator, &irrigator_settings))
	{
		return;	//success
	}

	// cannot read file => replace settings with default settings
	irrigator_settings = irrigator_defaultSettings;
	storage_save(storage_irrigator, &irrigator_settings);
}
