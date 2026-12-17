/*
 * Copyright 2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <assert.h>
#include <stddef.h>

#include <drivers/arm/css/scmi.h>
#include <lib/mmio.h>
#include <lib/spinlock.h>

#include <imx95_bl2_private.h>
#include <platform_def.h>
#include <scmi_private.h>

/*
 * On i.MX95 the clock tree and the pad mux belong to the System Manager, so
 * BL2 has to ask for its clocks and pins over SCMI, as U-Boot SPL does.
 *
 * The System Manager gives the peripherals BL2 needs (debug UART, uSDHC and
 * their pads) to the "AP-NS" agent, which is reached through MU2. The "AP-S"
 * agent on MU1, the one BL31 talks to, only owns the A55 cores and is refused
 * these requests. So BL2 uses MU2, exactly like U-Boot SPL (which also runs
 * at EL3).
 *
 * TF-A's SCMI driver has no clock or pin control protocol support, so the
 * few messages needed are built here.
 */
#define SCMI_PROTO_CLOCK		U(0x14)
#define SCMI_CLOCK_RATE_SET		U(0x5)
#define SCMI_CLOCK_RATE_GET		U(0x6)
#define SCMI_CLOCK_CONFIG_SET		U(0x7)
#define SCMI_CLOCK_PARENT_SET		U(0xD)
#define SCMI_CLOCK_CONFIG_ENABLE	U(1)

#define SCMI_PROTO_PINCTRL		U(0x19)
#define SCMI_PINCTRL_SETTINGS_CONFIGURE	U(0x6)
#define SCMI_PINCTRL_NUM_CFGS_SHIFT	U(2)
/* NXP specific configuration types */
#define SCMI_PINCTRL_TYPE_MUX		U(192)
#define SCMI_PINCTRL_TYPE_CONFIG	U(193)

static void mu_ring_doorbell(struct scmi_channel_plat_info *plat_info)
{
	uint32_t db = mmio_read_32(plat_info->db_reg_addr) &
		      (plat_info->db_preserve_mask);

	mmio_write_32(plat_info->db_reg_addr, db | plat_info->db_modify_mask);
}

static scmi_channel_plat_info_t bl2_scmi_plat_info = {
	.scmi_mbx_mem = IMX95_BL2_SCMI_PAYLOAD_BASE,
	.db_reg_addr = IMX95_BL2_SCMI_MU_BASE + MU_GCR_OFF,
	.db_preserve_mask = 0xfffffffe,
	.db_modify_mask = 0x1,
	.ring_doorbell = &mu_ring_doorbell,
};

static spinlock_t bl2_scmi_lock;

static scmi_channel_t bl2_scmi_channel = {
	.info = &bl2_scmi_plat_info,
	.lock = &bl2_scmi_lock,
	.is_initialized = 1,
};

/* Send one SCMI command; returns the SCMI status word of the response */
int imx95_bl2_scmi_xfer(uint32_t proto, uint32_t msg,
			const uint32_t *in, unsigned int num_in,
			uint32_t *out, unsigned int num_out)
{
	scmi_channel_t *ch = &bl2_scmi_channel;
	mailbox_mem_t *mbx_mem;
	unsigned int i;
	int status;

	scmi_get_channel(ch);

	mbx_mem = (mailbox_mem_t *)(ch->info->scmi_mbx_mem);
	mbx_mem->msg_header = SCMI_MSG_CREATE(proto, msg, 0);
	mbx_mem->len = sizeof(mbx_mem->msg_header) + (num_in * sizeof(uint32_t));
	mbx_mem->flags = SCMI_FLAG_RESP_POLL;
	for (i = 0U; i < num_in; i++) {
		mmio_write_32((uintptr_t)&mbx_mem->payload[i], in[i]);
	}

	scmi_send_sync_command(ch);

	status = (int)mmio_read_32((uintptr_t)&mbx_mem->payload[0]);
	for (i = 0U; i < num_out; i++) {
		out[i] = mmio_read_32((uintptr_t)&mbx_mem->payload[i + 1U]);
	}

	scmi_put_channel(ch);

	return status;
}

int imx95_bl2_clock_parent_set(uint32_t clk, uint32_t parent)
{
	uint32_t msg[2] = { clk, parent };

	return imx95_bl2_scmi_xfer(SCMI_PROTO_CLOCK, SCMI_CLOCK_PARENT_SET,
				   msg, 2U, NULL, 0U);
}

int imx95_bl2_clock_rate_set(uint32_t clk, uint32_t rate)
{
	/* flags (synchronous, round down), clock, rate low, rate high */
	uint32_t msg[4] = { 0U, clk, rate, 0U };

	return imx95_bl2_scmi_xfer(SCMI_PROTO_CLOCK, SCMI_CLOCK_RATE_SET,
				   msg, 4U, NULL, 0U);
}

int imx95_bl2_clock_rate_get(uint32_t clk, uint32_t *rate)
{
	uint32_t val[2] = { 0U, 0U };
	int ret;

	ret = imx95_bl2_scmi_xfer(SCMI_PROTO_CLOCK, SCMI_CLOCK_RATE_GET,
				  &clk, 1U, val, 2U);
	*rate = val[0];

	return ret;
}

int imx95_bl2_clock_enable(uint32_t clk)
{
	/* clock, attributes, extended config value (unused) */
	uint32_t msg[3] = { clk, SCMI_CLOCK_CONFIG_ENABLE, 0U };

	return imx95_bl2_scmi_xfer(SCMI_PROTO_CLOCK, SCMI_CLOCK_CONFIG_SET,
				   msg, 3U, NULL, 0U);
}

/* pin: IOMUXC mux register offset / 4 */
int imx95_bl2_pin_setup(uint32_t pin, uint32_t mux, uint32_t pad_cfg)
{
	uint32_t msg[7];

	msg[0] = pin;
	msg[1] = 0xFFFFFFFFU;	/* no function selected */
	msg[2] = 2U << SCMI_PINCTRL_NUM_CFGS_SHIFT;	/* two configs, pin */
	msg[3] = SCMI_PINCTRL_TYPE_MUX;
	msg[4] = mux;
	msg[5] = SCMI_PINCTRL_TYPE_CONFIG;
	msg[6] = pad_cfg;

	return imx95_bl2_scmi_xfer(SCMI_PROTO_PINCTRL,
				   SCMI_PINCTRL_SETTINGS_CONFIGURE,
				   msg, 7U, NULL, 0U);
}
