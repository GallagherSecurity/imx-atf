/*
 * Copyright 2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <plat/common/platform.h>

extern char imx95_rotpk_hash[], imx95_rotpk_hash_end[];

/*
 * The root of trust public key hash is built into BL2 (imx95_rotpk.S). The
 * key itself travels in the FIP's certificates and is accepted only if its
 * hash matches. BL2 is in turn covered by the boot ROM's own authentication
 * of the boot container.
 */
int plat_get_rotpk_info(void *cookie, void **key_ptr, unsigned int *key_len,
			unsigned int *flags)
{
	*key_ptr = imx95_rotpk_hash;
	*key_len = imx95_rotpk_hash_end - imx95_rotpk_hash;
	*flags = ROTPK_IS_HASH;

	return 0;
}

/* No anti-rollback counter storage yet: every certificate must carry 0 */
int plat_get_nv_ctr(void *cookie, unsigned int *nv_ctr)
{
	*nv_ctr = 0;

	return 0;
}

int plat_set_nv_ctr(void *cookie, unsigned int nv_ctr)
{
	return 1;
}

int plat_get_mbedtls_heap(void **heap_addr, size_t *heap_size)
{
	return get_mbedtls_heap_helper(heap_addr, heap_size);
}
