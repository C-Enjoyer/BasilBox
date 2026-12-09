/*
 * irrigator.h
 *
 *  Created on: 08.12.2026
 *      Author: FloMo
 */

#ifndef INC_IRRIGATOR_H_
#define INC_IRRIGATOR_H_

#include <stdint.h>

typedef enum irrigator_index
{
	irrigator_1,
	irrigator_2,

	irrigator_max

} irrigator_index_t;

typedef struct irrigator_settings
{
	uint32_t milliliters;	// water amount [ml]
	uint32_t time;			// irrigation interval [s]
	uint32_t timeToFirst; 	// time till first irrigation [s]
	double flowLperS; 		// to be tested, depends on pipes, etc. [l/s] (original: 0.003688f)

} irrigator_settings_t;

typedef struct irrigator_storageStruct
{
	irrigator_settings_t settings[irrigator_max];

} irrigator_storageStruct_t;

void irrigator_init(void);
void irrigator_mainLoop(void);
void irrigator_timer_1ms(void);

#endif /* INC_IRRIGATOR_H_ */
