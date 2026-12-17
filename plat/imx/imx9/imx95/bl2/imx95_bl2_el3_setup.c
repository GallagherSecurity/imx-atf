/*
 * Copyright 2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <arch_helpers.h>
#include <common/bl_common.h>
#include <common/debug.h>
#include <drivers/arm/css/scmi.h>
#include <drivers/console.h>
#include <drivers/delay_timer.h>
#include <drivers/generic_delay_timer.h>
#include <lib/mmio.h>
#include <lib/xlat_tables/xlat_tables_v2.h>
#include <plat/common/platform.h>

#include <imx8_lpuart.h>
#include <imx95_bl2_private.h>
#include <plat_imx8.h>
#include <platform_def.h>

void plat_imx_io_setup(void);

/* UART1 pads: pin id is the IOMUXC mux register offset / 4 */
#define IMX95_PIN_UART1_RXD		U(116)
#define IMX95_PIN_UART1_TXD		U(117)
/* Pad setting, as in the U-Boot/Linux device tree for LPUART1 */
#define IMX95_PAD_LPUART1		U(0x31e)

#define LPUART_OSR			U(16)
#define IMX95_UART_SETTLE_MS		U(10)

/*
 * Nothing before BL2 touches the A55 debug UART: the OEI and the System
 * Manager print on LPUART2, and TF-A's LPUART console driver only writes
 * characters, it expects the UART to be up already (U-Boot SPL does that in
 * the usual boot flow). So enable the clock, mux the pads and program the
 * baud rate here.
 */
static void imx95_bl2_uart_setup(int status[3], uint32_t *rate)
{
	uint32_t sbr;

	status[0] = imx95_bl2_clock_enable(IMX95_SCMI_CLK_LPUART1);
	status[1] = imx95_bl2_clock_rate_get(IMX95_SCMI_CLK_LPUART1, rate);
	if ((status[1] != SCMI_E_SUCCESS) || (*rate == 0U)) {
		*rate = IMX_BOOT_UART_CLK_IN_HZ;
	}

	status[2] = imx95_bl2_pin_setup(IMX95_PIN_UART1_RXD, 0U,
					IMX95_PAD_LPUART1);
	if (status[2] == SCMI_E_SUCCESS) {
		status[2] = imx95_bl2_pin_setup(IMX95_PIN_UART1_TXD, 0U,
						IMX95_PAD_LPUART1);
	}

	/* 8N1, transmitter and receiver off while the baud rate changes */
	mmio_write_32(IMX_LPUART_BASE + CTRL, 0U);
	sbr = (*rate + ((LPUART_OSR * IMX_CONSOLE_BAUDRATE) / 2U)) /
	      (LPUART_OSR * IMX_CONSOLE_BAUDRATE);
	mmio_write_32(IMX_LPUART_BASE + BAUD,
		      LPUART_BAUD_OSR(LPUART_OSR - 1U) | LPUART_BAUD_SBR(sbr));
	mmio_write_32(IMX_LPUART_BASE + CTRL, CTRL_TE | CTRL_RE);

	/*
	 * The TX line has only just been driven to its idle level. Give the
	 * receiver at the other end time to see it idle before the first
	 * character, or the first lines of output are lost.
	 */
	mdelay(IMX95_UART_SETTLE_MS);
}

/*
 * BL2 takes the place of U-Boot SPL: it is started at EL3 once the OEI has
 * trained DDR and the System Manager is running. What is left to do here is
 * to bring up the console and the FIP source, and to load and authenticate
 * the FIP.
 */
void bl2_el3_early_platform_setup(u_register_t arg0, u_register_t arg1,
				  u_register_t arg2, u_register_t arg3)
{
	static console_t console;
	int status[3];
	uint32_t rate;

	/* mdelay()/udelay() are needed from here on */
	write_cntfrq_el0(COUNTER_FREQUENCY);
	generic_delay_timer_init();

	imx95_bl2_uart_setup(status, &rate);

	console_lpuart_register(IMX_LPUART_BASE, IMX_BOOT_UART_CLK_IN_HZ,
				IMX_CONSOLE_BAUDRATE, &console);
	console_set_scope(&console, CONSOLE_FLAG_BOOT | CONSOLE_FLAG_CRASH);



	if ((status[0] != SCMI_E_SUCCESS) || (status[1] != SCMI_E_SUCCESS) ||
	    (status[2] != SCMI_E_SUCCESS)) {
		WARN("LPUART1 setup: clock enable %d, rate get %d, pins %d\n",
		     status[0], status[1], status[2]);
	}
	INFO("LPUART1 clock %u Hz\n", rate);
		puts("chao: debug\n");

	/* Open handles to the FIP */
	plat_imx_io_setup();
}

void bl2_el3_plat_arch_setup(void)
{
	/*
	 * Run with the MMU and data cache on: hashing and signature checks
	 * over the FIP are very slow otherwise.
	 */
	mmap_add_region(BL2_BASE, BL2_BASE, BL2_LIMIT - BL2_BASE,
			MT_MEMORY | MT_RW | MT_SECURE);
	mmap_add_region(BL_CODE_BASE, BL_CODE_BASE,
			BL_CODE_END - BL_CODE_BASE,
			MT_CODE | MT_SECURE);
	/* FIP source and the BL31/BL32/BL33 load areas */
	mmap_add_region(IMX_BL2_DDR_BASE, IMX_BL2_DDR_BASE, IMX_BL2_DDR_SIZE,
			MT_MEMORY | MT_RW | MT_SECURE);
	/* Debug UART, System Manager message unit */
	mmap_add_region(AIPS1_BASE, AIPS1_BASE, AIPSx_SIZE,
			MT_DEVICE | MT_RW | MT_SECURE);
	/* EdgeLock Enclave message unit */
	mmap_add_region(ELE_MU_BASE, ELE_MU_BASE, 0x10000,
			MT_DEVICE | MT_RW | MT_SECURE);
	/* uSDHC */
	mmap_add_region(AIPS3_BASE, AIPS3_BASE, AIPSx_SIZE,
			MT_DEVICE | MT_RW | MT_SECURE);

	init_xlat_tables();

	enable_mmu_el3(0);
}

void bl2_platform_setup(void)
{
	/* First, so that it has the image load time to collect entropy */
	imx95_bl2_ele_start_rng();

#ifndef IMX_FIP_MMAP
	imx95_bl2_emmc_setup();
#endif
}

void bl2_plat_runtime_setup(void)
{
}

void bl2_el3_plat_prepare_exit(void)
{
	imx95_bl2_ele_wait_rng();
}

unsigned int plat_get_syscnt_freq2(void)
{
	return COUNTER_FREQUENCY;
}
