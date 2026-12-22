/*
 * sdk/bw2/port_reset_bw2.c -- the Black 2 port's power-on (sdk/port.h,
 * bw_port_reset).
 *
 * sdk/port_reset.c resets the machine and then every mod layer; the Black 2
 * link has no mod layer (sdk/bw2/mod_off.c), so this is the machine's part
 * alone, in the same order: the game's threads stop, the layers are
 * unjoined, the address space (with the cartridge header the boot code
 * leaves in it), the OS layer, the PXI, the divider and the card's SPI go
 * back to power-on, and the layers are joined again.
 */

#include "arm7/arm7.h"
#include "bw2/dsprot_bw2.h"
#include "cp.h"
#include "dsmem.h"
#include "firmware.h"
#include "os.h"
#include "port.h"
#include "pxi.h"

void bw_port_reset(void)
{
    bw_os_stop_threads();
    bw_os_set_cpu_step(NULL);
    bw_pxi_set_irq_sink(NULL);

    bw_ds_reset();
    bw2_card_boot_reset();
    bw_firmware_apply();
    bw_os_reset();
    bw_pxi_reset();
    bw_cp_reset();
    bw_card_spi_reset();

    bw_pxi_set_irq_sink(bw_os_raise_irq);
    bw_os_set_cpu_step(bw_arm7_step);
}

void bw_port_restart(void)
{
    bw_os_stop_threads();
    bw_port_reset();
}
