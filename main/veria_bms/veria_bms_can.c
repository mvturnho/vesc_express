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

/*
 * The veria_bms component was written for a separate MCP2515 CAN controller.
 * This file provides the functions of its mcp2515.h on top of comm_can, so that
 * the component is used without changes. Its mcp2515.c is not compiled.
 */

#include "veria_bms_can.h"
#include "conf_general.h"
#include "bms.h"
#include "comm_can.h"

#include "veria_bms.h"
#include "mcp2515.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#ifndef CAN_TX_GPIO_NUM
#error "The Veria BMS bridge requires a board with CAN"
#endif

// Settings
#define BMS_TIMEOUT_MS		10000

// Response IDs of the BMS
#define SID_WRITE_RSP		0x1E0
#define SID_READ_RSP		0x1E1

static mcp2515_rx_cb_t m_rx_cb = NULL;
static volatile TickType_t m_last_rx = 0;

static bool sid_rx(uint32_t id, uint8_t *data, uint8_t len) {
	if (id != SID_WRITE_RSP && id != SID_READ_RSP) {
		return false;
	}

	m_last_rx = xTaskGetTickCount();
	m_rx_cb(id, data, len);
	return true;
}

esp_err_t mcp2515_init(const mcp2515_config_t *cfg, mcp2515_rx_cb_t rx_cb) {
	(void)cfg; // Pins and baud rate come from comm_can

	m_rx_cb = rx_cb;
	comm_can_set_sid_rx_callback(sid_rx);
	return ESP_OK;
}

esp_err_t mcp2515_transmit_std(uint16_t sid, const uint8_t *data, uint8_t len) {
	// The component keeps polling but does not clear the values when the BMS
	// is gone. Do that here, so that old values are not shown as current ones.
	if (bms_get_values()->can_id == CONFIG_VERIA_BMS_NODE_ID &&
			(xTaskGetTickCount() - m_last_rx) > pdMS_TO_TICKS(BMS_TIMEOUT_MS)) {
		bms_init();
	}

	comm_can_transmit_sid(sid, data, len);
	return ESP_OK;
}

bool mcp2515_is_running(void) {
	return true; // comm_can recovers from bus errors by itself
}

// Without a handler, bms.c forwards charge, balance and reset commands as VESC
// frames to the CAN ID above. The Veria BMS does not know those.
static void ignore_cmd(COMM_PACKET_ID cmd, int param1, int param2) {
	(void)cmd; (void)param1; (void)param2;
}

void veria_bms_can_init(void) {
	static const mcp2515_config_t unused = {0};

	bms_register_cmd_handler(ignore_cmd);

	if (veria_bms_init(CONFIG_VERIA_BMS_NODE_ID, &unused) == ESP_OK) {
		veria_bms_start();
	}
}
