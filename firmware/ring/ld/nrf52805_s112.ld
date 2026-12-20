/* S112 7.2.0 on nRF52805-xxAA (192 KB flash, 24 KB RAM). */
SEARCH_DIR(.)
GROUP(-lgcc -lc -lnosys)

MEMORY
{
  FLASH (rx) : ORIGIN = 0x19000, LENGTH = 0x17000
  RAM (rwx) :  ORIGIN = 0x20002400, LENGTH = 0x3C00
}

INCLUDE "nrf_common.ld"
