# Veria BMS bridge

Reads a Veria BMS over the internal CAN bus of the Express and provides the values as a VESC BMS: BMS page in
VESC Tool, `COMM_BMS_GET_VALUES` and the LispBM BMS functions. Off by default. No MCP2515 is used.

- `external/veria_bms` is a submodule and is used without changes. `veria_bms_can.c` connects it to `comm_can`.
- Get it with `git submodule update --init`, then enable *Veria BMS bridge* in `menuconfig`.
- Connect CAN-H, CAN-L and ground of the BMS to the CAN port of the Express. The bus runs at 500 kbit/s, which is
  also the Express default. Do not change the CAN baud rate in VESC Tool.
- The bridge only sends SBS read requests and the writes that select a cell or NTC. Charge, balance and reset
  commands from VESC Tool are ignored.
- Values are cleared when the BMS has not answered for 10 s.
- The component reports absolute SOC as SOH. Absolute SOC follows the charge level, so SOH is not reliable.
- The balancing state is always reported as off.
- Pack voltage and current are read without the SBS scale factors (VSCALE, IPSCALE). Compare them once with the sum
  of the cells and with a measured current.
- Protocol documents: `external/veria_bms/doc/`.
- A native library that sets its own standard-ID CAN callback replaces the one of the bridge.
