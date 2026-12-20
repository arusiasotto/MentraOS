SDK ?= $(CURDIR)/.deps/nRF5_SDK_17.1.0_ddde560
GCC_PATH ?= $(HOME)/.platformio/packages/toolchain-gccarmnoneeabi/bin
CC := $(GCC_PATH)/arm-none-eabi-gcc
OBJCOPY := $(GCC_PATH)/arm-none-eabi-objcopy
SIZE := $(GCC_PATH)/arm-none-eabi-size
PROBE ?= $(HOME)/.local/bin/probe-rs
CHIP := nRF52805_xxAA
BUILD := $(CURDIR)/build
SD_HEX := $(SDK)/components/softdevice/s112/hex/s112_nrf52_7.2.0_softdevice.hex

SRCS := \
  src/main.c \
  src/ble_kf.c \
  src/buttons.c \
  src/battery.c \
  src/power.c \
  src/millis.c \
  src/log.c \
  src/rtt.c \
  $(SDK)/modules/nrfx/mdk/system_nrf52.c

ASMS := src/ram_on.S
NORDIC_STARTUP := $(SDK)/modules/nrfx/mdk/gcc_startup_nrf52805.S
NORDIC_STARTUP_O := $(BUILD)/gcc_startup_nrf52805.o

INCLUDES := \
  -I$(CURDIR) \
  -I$(CURDIR)/include \
  -I$(SDK)/modules/nrfx/mdk \
  -I$(SDK)/components/softdevice/s112/headers \
  -I$(SDK)/components/softdevice/s112/headers/nrf52 \
  -I$(SDK)/components/toolchain/cmsis/include

CFLAGS := \
  -mcpu=cortex-m4 -mthumb -mabi=aapcs -mfloat-abi=soft \
  -DNRF52805_XXAA -DNRF52 -DNRF52_SERIES \
  -DSOFTDEVICE_PRESENT -DS112 -DNRF_SD_BLE_API_VERSION=7 \
  -D__HEAP_SIZE=512 -D__STACK_SIZE=2048 \
  -D__STARTUP_CLEAR_BSS -D__START=main \
  -Wall -Wextra -Wno-unused-parameter \
  -ffunction-sections -fdata-sections -fno-strict-aliasing -fno-builtin \
  -Os -g3 \
  $(INCLUDES)

LDFLAGS := \
  -mcpu=cortex-m4 -mthumb -mabi=aapcs -mfloat-abi=soft \
  -T$(CURDIR)/ld/nrf52805_s112.ld \
  -L$(SDK)/modules/nrfx/mdk \
  -Wl,--nmagic -Wl,--gc-sections -Wl,-Map,$(BUILD)/ring.map \
  --specs=nano.specs --specs=nosys.specs

OBJS := $(patsubst %.c,$(BUILD)/%.o,$(SRCS))
OBJS += $(patsubst %.S,$(BUILD)/%.o,$(ASMS))
OBJS += $(NORDIC_STARTUP_O)

$(NORDIC_STARTUP_O): $(NORDIC_STARTUP)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DReset_Handler=NordicReset_Handler -c $< -o $@.tmp
	$(OBJCOPY) --remove-section=.isr_vector $@.tmp $@
	rm -f $@.tmp

.PHONY: all deps clean flash flash-app flash-wake rtt rtt-adv size cpu-test flash-cpu-test flash-adv-test sd-jump flash-sd-jump flash-sd-boot rtt-sd-boot flash-sd-adv rtt-sd-adv

all: $(SDK) $(BUILD)/ring.hex size

$(SDK):
	$(CURDIR)/scripts/fetch-deps.sh

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.S
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/ring.elf: $(OBJS)
	@mkdir -p $(BUILD)
	$(CC) $(LDFLAGS) $(OBJS) -o $@ -lc -lnosys -lgcc

$(BUILD)/ring.hex: $(BUILD)/ring.elf
	$(OBJCOPY) -O ihex $< $@

size: $(BUILD)/ring.elf
	$(SIZE) $<

deps:
	$(CURDIR)/scripts/fetch-deps.sh

flash: $(BUILD)/ring.hex
	$(PROBE) erase --chip $(CHIP)
	$(PROBE) download --chip $(CHIP) --binary-format hex $(SD_HEX)
	$(PROBE) download --chip $(CHIP) --binary-format hex $(BUILD)/ring.hex
	$(PROBE) reset --chip $(CHIP)

flash-app: $(BUILD)/ring.hex
	$(PROBE) download --chip $(CHIP) --binary-format hex $(BUILD)/ring.hex
	$(PROBE) reset --chip $(CHIP)

flash-wake: $(BUILD)/ring.hex
	$(CURDIR)/scripts/wake-flash.sh

rtt:
	$(PROBE) attach --chip $(CHIP) $(BUILD)/ring.elf

rtt-adv:
	$(PROBE) attach --chip $(CHIP) $(BUILD)/adv_test.elf

CPUTEST_SRCS := src/cpu_test.c src/rtt.c $(SDK)/modules/nrfx/mdk/system_nrf52.c
CPUTEST_OBJS := $(BUILD)/cpu-test/cpu_test.o $(BUILD)/cpu-test/rtt.o $(BUILD)/cpu-test/system_nrf52.o
CPUTEST_OBJS += $(BUILD)/src/ram_on.o $(NORDIC_STARTUP_O)

$(BUILD)/cpu-test/cpu_test.o: src/cpu_test.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/cpu-test/rtt.o: src/rtt.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/cpu-test/system_nrf52.o: $(SDK)/modules/nrfx/mdk/system_nrf52.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/cpu_test.elf: $(CPUTEST_OBJS)
	$(CC) -mcpu=cortex-m4 -mthumb -mabi=aapcs -mfloat-abi=soft \
	  -T$(CURDIR)/ld/nrf52805_nosd.ld -L$(SDK)/modules/nrfx/mdk \
	  -Wl,--gc-sections --specs=nano.specs --specs=nosys.specs \
	  $(CPUTEST_OBJS) -o $@ -lc -lnosys -lgcc

cpu-test: $(BUILD)/cpu_test.elf
	$(SIZE) $<

flash-cpu-test: $(BUILD)/cpu_test.elf
	$(PROBE) erase --chip $(CHIP)
	$(PROBE) download --chip $(CHIP) $(BUILD)/cpu_test.elf
	$(PROBE) reset --chip $(CHIP)

ADVTEST_OBJS := \
  $(BUILD)/adv-test/adv_test.o \
  $(BUILD)/adv-test/log.o \
  $(BUILD)/adv-test/rtt.o \
  $(BUILD)/adv-test/system_nrf52.o \
  $(BUILD)/src/ram_on.o \
  $(NORDIC_STARTUP_O)

$(BUILD)/adv-test/adv_test.o: src/adv_test.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/adv-test/log.o: src/log.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/adv-test/rtt.o: src/rtt.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/adv-test/system_nrf52.o: $(SDK)/modules/nrfx/mdk/system_nrf52.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/adv_test.elf: $(ADVTEST_OBJS)
	$(CC) -mcpu=cortex-m4 -mthumb -mabi=aapcs -mfloat-abi=soft \
	  -T$(CURDIR)/ld/nrf52805_nosd.ld -L$(SDK)/modules/nrfx/mdk \
	  -Wl,--gc-sections -Wl,-Map,$(BUILD)/adv_test.map --specs=nano.specs --specs=nosys.specs \
	  $(ADVTEST_OBJS) -o $@ -lc -lnosys -lgcc

flash-adv-test: $(BUILD)/adv_test.elf
	$(PROBE) erase --chip $(CHIP)
	$(PROBE) download --chip $(CHIP) $(BUILD)/adv_test.elf
	$(PROBE) reset --chip $(CHIP)

$(BUILD)/sd_jump.elf: src/sd_jump.S ld/nrf52805_s112.ld
	@mkdir -p $(BUILD)
	$(CC) -mcpu=cortex-m4 -mthumb -mabi=aapcs -mfloat-abi=soft \
	  -T$(CURDIR)/ld/nrf52805_s112.ld -L$(SDK)/modules/nrfx/mdk \
	  -nostartfiles -Wl,--nmagic -Wl,--gc-sections -Wl,-Map,$(BUILD)/sd_jump.map \
	  src/sd_jump.S -o $@

sd-jump: $(BUILD)/sd_jump.elf
	$(SIZE) $<

$(BUILD)/sd_jump.hex: $(BUILD)/sd_jump.elf
	$(OBJCOPY) -O ihex $< $@

flash-sd-jump: $(BUILD)/sd_jump.hex
	$(PROBE) erase --chip $(CHIP)
	$(PROBE) download --chip $(CHIP) --binary-format hex $(SD_HEX)
	$(PROBE) download --chip $(CHIP) --binary-format hex $(BUILD)/sd_jump.hex
	$(PROBE) reset --chip $(CHIP)

SDBOOT_OBJS := \
  $(BUILD)/sd-boot/sd_boot.o \
  $(BUILD)/sd-boot/rtt.o \
  $(BUILD)/sd-boot/system_nrf52.o \
  $(BUILD)/src/ram_on.o \
  $(NORDIC_STARTUP_O)

$(BUILD)/sd-boot/sd_boot.o: src/sd_boot.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/sd-boot/rtt.o: src/rtt.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/sd-boot/system_nrf52.o: $(SDK)/modules/nrfx/mdk/system_nrf52.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/sd_boot.elf: $(SDBOOT_OBJS)
	$(CC) $(LDFLAGS) -Wl,-Map,$(BUILD)/sd_boot.map $(SDBOOT_OBJS) -o $@ -lc -lnosys -lgcc

$(BUILD)/sd_boot.hex: $(BUILD)/sd_boot.elf
	$(OBJCOPY) -O ihex $< $@

flash-sd-boot: $(BUILD)/sd_boot.hex
	$(PROBE) erase --chip $(CHIP)
	$(PROBE) download --chip $(CHIP) --binary-format hex $(SD_HEX)
	$(PROBE) download --chip $(CHIP) --binary-format hex $(BUILD)/sd_boot.hex
	$(PROBE) reset --chip $(CHIP)

rtt-sd-boot:
	$(PROBE) attach --chip $(CHIP) $(BUILD)/sd_boot.elf

SDADV_OBJS := \
  $(BUILD)/sd-adv/sd_adv.o \
  $(BUILD)/sd-adv/log.o \
  $(BUILD)/sd-adv/rtt.o \
  $(BUILD)/sd-adv/system_nrf52.o \
  $(BUILD)/src/ram_on.o \
  $(NORDIC_STARTUP_O)

$(BUILD)/sd-adv/sd_adv.o: src/sd_adv.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/sd-adv/log.o: src/log.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/sd-adv/rtt.o: src/rtt.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/sd-adv/system_nrf52.o: $(SDK)/modules/nrfx/mdk/system_nrf52.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/sd_adv.elf: $(SDADV_OBJS)
	$(CC) $(LDFLAGS) -Wl,-Map,$(BUILD)/sd_adv.map $(SDADV_OBJS) -o $@ -lc -lnosys -lgcc

$(BUILD)/sd_adv.hex: $(BUILD)/sd_adv.elf
	$(OBJCOPY) -O ihex $< $@

flash-sd-adv: $(BUILD)/sd_adv.hex
	$(PROBE) erase --chip $(CHIP)
	$(PROBE) download --chip $(CHIP) --binary-format hex $(SD_HEX)
	$(PROBE) download --chip $(CHIP) --binary-format hex $(BUILD)/sd_adv.hex
	$(PROBE) reset --chip $(CHIP)

rtt-sd-adv:
	$(PROBE) attach --chip $(CHIP) $(BUILD)/sd_adv.elf

clean:
	rm -rf $(BUILD)
