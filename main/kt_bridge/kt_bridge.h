/*
	Receive-only Kunteng (KT) telemetry source for VESC Express.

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

#ifndef MAIN_KT_BRIDGE_KT_BRIDGE_H_
#define MAIN_KT_BRIDGE_KT_BRIDGE_H_

#include "sdkconfig.h"

#include <stdint.h>
#include <stdbool.h>

typedef void (*kt_reply_func)(unsigned char *data, unsigned int len);

#if CONFIG_KT_BRIDGE_ENABLED

#include "kt_decoder.h"

// Line states, values as in doc/kt/WIRE_CONTRACT.md
typedef enum {
	KT_LINE_UNAVAILABLE = 0,
	KT_LINE_NO_DATA = 1,
	KT_LINE_FRESH = 2,
	KT_LINE_STALE = 3,
} kt_line_state;

#define KT_AGE_NONE		0xFFFF

// Field mask, bits as in doc/kt/WIRE_CONTRACT.md
#define KT_FIELD_ASSIST			(1 << 0)
#define KT_FIELD_BATTERY		(1 << 1)
#define KT_FIELD_FAULT			(1 << 2)
#define KT_FIELD_MOVEMENT		(1 << 3)
#define KT_FIELD_WHEEL_PERIOD	(1 << 4)
#define KT_FIELD_WHEEL_CODE		(1 << 5)
#define KT_FIELD_LIGHT			(1 << 6)

typedef struct {
	kt_line_state state;
	uint16_t age_ms;			// KT_AGE_NONE if nothing was received or if too old
	kt_variant variant;
	uint32_t frames_ok;
	uint32_t checksum_errors;
	uint32_t bytes_dropped;
} kt_line_status;

typedef struct {
	kt_line_status controller;
	kt_line_status display;
	uint16_t valid_fields;		// KT_FIELD_*. Values without their bit must not be used.
	kt_controller_data controller_data;
	kt_display_data display_data;
} kt_snapshot;

/**
 * Lock both RX pins as inputs and start listening. Call as early as possible,
 * as GPIO21 is an output (U0TXD) on the ESP32-C3 until this has run.
 */
void kt_bridge_init(void);

void kt_bridge_get_snapshot(kt_snapshot *snapshot);

/**
 * Handle a VESC packet, with data starting after the packet ID. Returns false
 * if the packet is not for the bridge and must be processed as usual.
 */
bool kt_bridge_process_packet(uint8_t packet_id, const uint8_t *data, unsigned int len,
		kt_reply_func reply_func);

// True for resources that the rest of the firmware must leave alone.
bool kt_bridge_owns_uart(int uart_num);
bool kt_bridge_owns_pin(int pin);

#else

static inline void kt_bridge_init(void) {}
static inline bool kt_bridge_owns_uart(int uart_num) { (void)uart_num; return false; }
static inline bool kt_bridge_owns_pin(int pin) { (void)pin; return false; }
static inline bool kt_bridge_process_packet(uint8_t packet_id, const uint8_t *data,
		unsigned int len, kt_reply_func reply_func) {
	(void)packet_id; (void)data; (void)len; (void)reply_func;
	return false;
}

#endif

#endif /* MAIN_KT_BRIDGE_KT_BRIDGE_H_ */
