/*
 * Copyright 2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef IMX95_BL2_PRIVATE_H
#define IMX95_BL2_PRIVATE_H

#include <stdint.h>

/* SCMI requests to the System Manager, see imx95_bl2_scmi.c */
int imx95_bl2_scmi_xfer(uint32_t proto, uint32_t msg,
			const uint32_t *in, unsigned int num_in,
			uint32_t *out, unsigned int num_out);
int imx95_bl2_clock_parent_set(uint32_t clk, uint32_t parent);
int imx95_bl2_clock_rate_set(uint32_t clk, uint32_t rate);
int imx95_bl2_clock_rate_get(uint32_t clk, uint32_t *rate);
int imx95_bl2_clock_enable(uint32_t clk);
int imx95_bl2_pin_setup(uint32_t pin, uint32_t mux, uint32_t pad_cfg);

void imx95_bl2_emmc_setup(void);

void imx95_bl2_ele_start_rng(void);
void imx95_bl2_ele_wait_rng(void);

#endif /* IMX95_BL2_PRIVATE_H */
