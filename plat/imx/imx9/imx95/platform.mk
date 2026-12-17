#
# Copyright 2022-2025 NXP
#
# SPDX-License-Identifier: BSD-3-Clause
#

PLAT_INCLUDES		:=	-Iplat/imx/common/include		\
				-Iplat/imx/imx9/common/include		\
				-Iplat/imx/imx9/imx95/include		\
				-Idrivers/arm/css/scmi			\
				-Idrivers/nxp/scmi/vendor

# Translation tables library
include lib/xlat_tables_v2/xlat_tables.mk

USE_GIC_DRIVER=3
GICV3_SUPPORT_GIC600  :=      1

BL31_SOURCES		+=	drivers/arm/css/scmi/scmi_common.c		\
				drivers/arm/css/scmi/scmi_base_proto.c		\
				drivers/arm/css/scmi/scmi_pwr_dmn_proto.c	\
				drivers/arm/css/scmi/scmi_sys_pwr_proto.c	\
				drivers/delay_timer/delay_timer.c		\
				drivers/delay_timer/generic_delay_timer.c	\
				drivers/nxp/scmi/vendor/scmi_imx9.c		\
				plat/common/aarch64/crash_console_helpers.S     \
				plat/common/plat_psci_common.c		\
				plat/imx/common/plat_imx8_gic.c			\
				plat/imx/common/imx_bl31_common.c		\
				plat/imx/common/imx_sip_handler.c		\
				plat/imx/common/imx_sip_svc.c			\
				plat/imx/common/imx9_sm_sema.c			\
				plat/imx/common/lpuart_console.S		\
				plat/imx/imx9/common/scmi/scmi_client.c		\
				plat/imx/imx9/common/imx9_bl31_setup.c		\
				plat/imx/imx9/common/imx9_psci_common.c		\
				plat/imx/imx9/common/imx9_sys_sleep.c		\
				plat/imx/imx9/common/ele_api.c			\
				plat/imx/imx9/common/aarch64/plat_helpers.S	\
				plat/imx/imx9/common/plat_topology.c		\
				plat/imx/imx9/imx95/imx95_bl31_setup.c		\
				plat/imx/imx9/imx95/imx95_m7.c			\
				plat/imx/imx9/imx95/imx95_lmm.c			\
				plat/imx/imx9/imx95/imx95_psci.c		\
				lib/cpus/aarch64/cortex_a55.S			\
				${IMX_GIC_SOURCES}				\
				${XLAT_TABLES_LIB_SRCS}

ifeq (${SPD},trusty)
	BL31_SOURCES += plat/imx/common/ffa_shared_mem.c
endif

#
# Optional BL2 (IMX95_BL2=1): runs at EL3 in place of U-Boot SPL, loads
# BL31/BL32/BL33 from a FIP and authenticates it (TRUSTED_BOARD_BOOT=1)
# against a root of trust public key hash that is built into BL2.
#
# The FIP is read from the eMMC user area at byte offset IMX_FIP_MMC_BASE.
# With IMX95_FIP_MMAP=1 it is instead expected in DDR at IMX_FIP_BASE, put
# there by the boot ROM.
#
IMX95_BL2		?=	0
IMX95_FIP_MMAP		?=	0
IMX_FIP_MMC_BASE	?=	0x300000

ifeq (${IMX95_BL2},1)
PLAT_INCLUDES		+=	-Iinclude/common/tbbr				\
				-Iplat/imx/imx9/imx95/bl2

BL2_SOURCES		+=	common/desc_image_load.c			\
				drivers/arm/css/scmi/scmi_common.c		\
				drivers/delay_timer/delay_timer.c		\
				drivers/delay_timer/generic_delay_timer.c	\
				drivers/io/io_fip.c				\
				drivers/io/io_memmap.c				\
				drivers/io/io_storage.c				\
				plat/common/aarch64/crash_console_helpers.S	\
				plat/imx/common/imx_io_storage.c		\
				plat/imx/common/lpuart_console.S		\
				plat/imx/imx8m/imx8m_image_load.c		\
				plat/imx/imx9/common/aarch64/plat_helpers.S	\
				plat/imx/imx9/imx95/bl2/imx95_bl2_el3_setup.c	\
				plat/imx/imx9/imx95/bl2/imx95_bl2_mem_params_desc.c	\
				plat/imx/imx9/imx95/bl2/imx95_bl2_scmi.c	\
				plat/imx/imx9/imx95/bl2/imx95_bl2_ele.c		\
				lib/cpus/aarch64/cortex_a55.S			\
				${XLAT_TABLES_LIB_SRCS}

ifeq (${IMX95_FIP_MMAP},1)
# The FIP is read straight from memory
$(eval $(call add_define,IMX_FIP_MMAP))
else
$(eval $(call add_define,IMX_FIP_MMC_BASE))

PLAT_INCLUDES		+=	-Idrivers/imx/usdhc

BL2_SOURCES		+=	drivers/imx/usdhc/imx_usdhc.c			\
				drivers/io/io_block.c				\
				drivers/mmc/mmc.c				\
				plat/imx/imx9/imx95/bl2/imx95_bl2_emmc.c
endif

# Entered directly from the boot ROM, not from a TF-A BL1
RESET_TO_BL2		:=	1

ifneq (${TRUSTED_BOARD_BOOT},0)

include drivers/auth/mbedtls/mbedtls_crypto.mk
include drivers/auth/mbedtls/mbedtls_x509.mk

AUTH_MK := drivers/auth/auth.mk
$(info Including ${AUTH_MK})
include ${AUTH_MK}

AUTH_SOURCES		+=	drivers/auth/tbbr/tbbr_cot_common.c		\
				drivers/auth/tbbr/tbbr_cot_bl2.c

BL2_SOURCES		+=	${AUTH_SOURCES}					\
				plat/common/tbbr/plat_tbbr.c			\
				plat/imx/imx9/imx95/bl2/imx95_trusted_boot.c	\
				plat/imx/imx9/imx95/bl2/imx95_rotpk.S

# Root of trust key. Pass ROT_KEY=<private key .pem> to use your own; if the
# file does not exist a development RSA-2048 key is generated there.
ROT_KEY			?=	$(BUILD_PLAT)/rot_key.pem
ROTPK_HASH		=	$(BUILD_PLAT)/rotpk_sha256.bin

$(eval $(call add_define_val,ROTPK_HASH,'"$(ROTPK_HASH)"'))

$(BUILD_PLAT)/bl2/imx95_rotpk.o: $(ROTPK_HASH)

certificates: $(ROT_KEY)

$(ROT_KEY): | $(BUILD_PLAT)/
	$(s)echo "  OPENSSL $@"
	$(q)${OPENSSL_BIN_PATH}/openssl genrsa 2048 > $@ 2>/dev/null

$(ROTPK_HASH): $(ROT_KEY) | $(BUILD_PLAT)/
	$(s)echo "  OPENSSL $@"
	$(q)${OPENSSL_BIN_PATH}/openssl pkey -in $< -pubout -outform DER 2>/dev/null |\
	${OPENSSL_BIN_PATH}/openssl dgst -sha256 -binary > $@ 2>/dev/null
endif
endif

RESET_TO_BL31		:=	1
HW_ASSISTED_COHERENCY	:= 	1
USE_COHERENT_MEM	:=	0
PROGRAMMABLE_RESET_ADDRESS := 1
COLD_BOOT_SINGLE_CPU := 1
ERRATA_A55_1530923 := 1

SYS_PWR_FULL_CTRL ?= 0
$(eval $(call add_define,SYS_PWR_FULL_CTRL))

BL32_BASE               ?=      0x8C000000
BL32_SIZE               ?=      0x02000000
$(eval $(call add_define,BL32_BASE))
$(eval $(call add_define,BL32_SIZE))
