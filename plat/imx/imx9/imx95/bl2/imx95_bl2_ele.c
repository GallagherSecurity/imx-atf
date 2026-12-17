/*
 * Copyright 2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <errno.h>

#include <common/debug.h>
#include <drivers/delay_timer.h>
#include <lib/mmio.h>

#include <ele_api.h>
#include <imx95_bl2_private.h>
#include <platform_def.h>

/*
 * The EdgeLock Enclave's random number generator has to be started by a
 * command, and then needs some time to collect entropy. OP-TEE asks the ELE
 * for random data (its ASLR seed) as the very first thing and panics if it
 * gets none. U-Boot SPL starts the generator in the usual boot flow; BL2
 * takes its place, so it has to do it.
 */
#define ELE_START_RNG			U(0x17A30106)
#define ELE_RESP_SUCCESS		U(0xd6)

#define ELE_MU_RSR			(ELE_MU_BASE + 0x12c)
#define ELE_MU_TRx(i)			(ELE_MU_BASE + 0x200 + (i) * 4)
#define ELE_MU_RRx(i)			(ELE_MU_BASE + 0x280 + (i) * 4)

#define ELE_TRNG_STATUS_READY		U(0x3)
#define ELE_CSAL_STATUS_READY		U(0x2)

#define ELE_RESP_TIMEOUT_US		U(100000)
#define ELE_TRNG_READY_TIMEOUT_US	U(1000000)

/* Send a one word command; the response is two words, plus an optional one */
static int imx95_bl2_ele_cmd(uint32_t cmd, uint32_t *data)
{
	uint64_t timeout = timeout_init_us(ELE_RESP_TIMEOUT_US);
	uint32_t want = (data != NULL) ? 0x7U : 0x3U;
	uint32_t resp;

	mmio_write_32(ELE_MU_TRx(0), cmd);

	while ((mmio_read_32(ELE_MU_RSR) & want) != want) {
		if (timeout_elapsed(timeout)) {
			ERROR("ELE: no response to command 0x%x\n", cmd);
			return -ETIMEDOUT;
		}
	}

	(void)mmio_read_32(ELE_MU_RRx(0));
	resp = mmio_read_32(ELE_MU_RRx(1));
	if (data != NULL) {
		*data = mmio_read_32(ELE_MU_RRx(2));
	}

	if ((resp & 0xffU) != ELE_RESP_SUCCESS) {
		ERROR("ELE: command 0x%x failed, response 0x%x\n", cmd, resp);
		return -EIO;
	}

	return 0;
}

void imx95_bl2_ele_start_rng(void)
{
	if (imx95_bl2_ele_cmd(ELE_START_RNG, NULL) == 0) {
		INFO("ELE: RNG started\n");
	}
}

/* Called right before BL31: by now the RNG had the image load time to start */
void imx95_bl2_ele_wait_rng(void)
{
	uint64_t timeout = timeout_init_us(ELE_TRNG_READY_TIMEOUT_US);
	uint32_t state = 0U;

	do {
		if (imx95_bl2_ele_cmd(ELE_GET_TRNG_STATE, &state) != 0) {
			return;
		}

		if (((state & 0xffU) == ELE_TRNG_STATUS_READY) &&
		    (((state >> 8) & 0xffU) == ELE_CSAL_STATUS_READY)) {
			INFO("ELE: RNG ready\n");
			return;
		}

		mdelay(1);
	} while (!timeout_elapsed(timeout));

	WARN("ELE: RNG not ready, state 0x%x\n", state);
}
