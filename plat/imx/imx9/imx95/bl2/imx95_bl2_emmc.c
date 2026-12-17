/*
 * Copyright 2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <assert.h>

#include <arch_helpers.h>
#include <common/debug.h>
#include <drivers/arm/css/scmi.h>
#include <drivers/generic_delay_timer.h>
#include <drivers/mmc.h>
#include <lib/mmio.h>
#include <lib/utils_def.h>

#include <imx95_bl2_private.h>
#include <imx_usdhc.h>
#include <platform_def.h>

/* SD1 pads: pin id is the IOMUXC mux register offset / 4 */
#define IMX95_PIN_SD1_CLK		U(74)
#define IMX95_PIN_SD1_CMD		U(75)
#define IMX95_PIN_SD1_DATA0		U(76)
#define IMX95_PIN_SD1_DATA7		U(83)
#define IMX95_PIN_SD1_STROBE		U(84)
/* Pad settings, as in the U-Boot/Linux device tree for USDHC1 */
#define IMX95_PAD_USDHC1_CLK		U(0x158e)
#define IMX95_PAD_USDHC1_DATA		U(0x138e)

static void imx95_usdhc1_clock_setup(void)
{
	uint32_t rate = 0U;
	int ret;

	ret = imx95_bl2_clock_parent_set(IMX95_SCMI_CLK_USDHC1,
					 IMX95_SCMI_CLK_SYSPLL1_PFD1);
	if (ret != SCMI_E_SUCCESS) {
		WARN("USDHC1 clock parent set failed: %d\n", ret);
	}

	ret = imx95_bl2_clock_rate_set(IMX95_SCMI_CLK_USDHC1,
				       IMX95_USDHC_SRC_CLK_RATE);
	if (ret != SCMI_E_SUCCESS) {
		WARN("USDHC1 clock rate set failed: %d\n", ret);
	}

	ret = imx95_bl2_clock_enable(IMX95_SCMI_CLK_USDHC1);
	if (ret != SCMI_E_SUCCESS) {
		WARN("USDHC1 clock enable failed: %d\n", ret);
	}

	ret = imx95_bl2_clock_rate_get(IMX95_SCMI_CLK_USDHC1, &rate);
	if ((ret != SCMI_E_SUCCESS) || (rate != IMX95_USDHC_SRC_CLK_RATE)) {
		WARN("USDHC1 clock is %u Hz (status %d), expected %u Hz\n",
		     rate, ret, IMX95_USDHC_SRC_CLK_RATE);
	}
}

static void imx95_usdhc1_pin_setup(uint32_t pin, uint32_t pad_cfg)
{
	/* ALT0: USDHC1 */
	int ret = imx95_bl2_pin_setup(pin, 0U, pad_cfg);

	if (ret != SCMI_E_SUCCESS) {
		WARN("USDHC1 pin %u setup failed: %d\n", pin, ret);
	}
}

void imx95_bl2_emmc_setup(void)
{
	static struct mmc_device_info info;
	imx_usdhc_params_t params;
	uint32_t pin;

	/* The uSDHC driver relies on udelay() and timeouts */
	write_cntfrq_el0(COUNTER_FREQUENCY);
	generic_delay_timer_init();

	imx95_usdhc1_clock_setup();

	imx95_usdhc1_pin_setup(IMX95_PIN_SD1_CLK, IMX95_PAD_USDHC1_CLK);
	imx95_usdhc1_pin_setup(IMX95_PIN_SD1_CMD, IMX95_PAD_USDHC1_DATA);
	for (pin = IMX95_PIN_SD1_DATA0; pin <= IMX95_PIN_SD1_DATA7; pin++) {
		imx95_usdhc1_pin_setup(pin, IMX95_PAD_USDHC1_DATA);
	}
	imx95_usdhc1_pin_setup(IMX95_PIN_SD1_STROBE, IMX95_PAD_USDHC1_CLK);

	/*
	 * The uSDHC is a non-secure bus master: the System Manager does not
	 * let it touch the secure OCRAM BL2 runs from, nor the secure DDR the
	 * FIP is read to. Have it do its DMA on non-secure DDR instead.
	 */
	imx_usdhc_set_dma_bounce(IMX95_USDHC_DMA_BASE, IMX95_USDHC_DMA_SIZE);

	params.reg_base = IMX95_USDHC1_BASE;
	params.clk_rate = 25000000;
	params.bus_width = MMC_BUS_WIDTH_8;
	params.flags = 0;
	info.mmc_dev_type = MMC_IS_EMMC;
	info.ocr_voltage = OCR_3_3_3_4 | OCR_3_2_3_3;
	imx_usdhc_init(&params, &info);

	/* The FIP lives in the user data area, not in a boot partition */
	if (mmc_part_switch_user() != 0) {
		WARN("eMMC: switch to user area failed\n");
	}
}
