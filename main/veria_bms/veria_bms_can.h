/*
	Veria BMS on the internal CAN bus of VESC Express.

	This program is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef MAIN_VERIA_BMS_VERIA_BMS_CAN_H_
#define MAIN_VERIA_BMS_VERIA_BMS_CAN_H_

#include "sdkconfig.h"

#if CONFIG_VERIA_BMS_ENABLED
void veria_bms_can_init(void); // Call after comm_can_start()
#else
static inline void veria_bms_can_init(void) {}
#endif

#endif /* MAIN_VERIA_BMS_VERIA_BMS_CAN_H_ */
