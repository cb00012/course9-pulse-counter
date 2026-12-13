PROJECT := course9_counter
BUILD := build
PREFIX ?= arm-none-eabi-
DEMO_SIGNAL ?= 1
CC := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
CPU := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
CFLAGS := $(CPU) -DSTM32F429xx -DDEMO_SIGNAL=$(DEMO_SIGNAL) -Isrc \
 -Ivendor/CMSIS/Core/Include -Ivendor/CMSIS/Device/ST/STM32F4xx/Include \
 -std=c11 -O0 -g3 -ffunction-sections -fdata-sections -Wall -Wextra -Werror
LDFLAGS := $(CPU) -Tld/STM32F429ZITX_FLASH.ld --specs=nano.specs --specs=nosys.specs \
 -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(PROJECT).map
OBJECTS := $(BUILD)/main.o $(BUILD)/counter.o $(BUILD)/hardware.o $(BUILD)/syscalls.o \
 $(BUILD)/system.o $(BUILD)/startup.o
.PHONY: all flash size FORCE
all: $(BUILD)/$(PROJECT).elf $(BUILD)/$(PROJECT).hex $(BUILD)/$(PROJECT).bin size
$(BUILD):
	mkdir -p $(BUILD)
$(BUILD)/%.o: src/%.c src/counter.h src/hardware.h FORCE | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/system.o: vendor/CMSIS/Device/ST/STM32F4xx/Source/system_stm32f4xx.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/startup.o: startup/startup_stm32f429xx.s | $(BUILD)
	$(CC) $(CPU) -DSTM32F429xx -x assembler-with-cpp -c $< -o $@
$(BUILD)/$(PROJECT).elf: $(OBJECTS)
	$(CC) $(OBJECTS) $(LDFLAGS) -o $@
$(BUILD)/$(PROJECT).hex: $(BUILD)/$(PROJECT).elf
	$(OBJCOPY) -O ihex $< $@
$(BUILD)/$(PROJECT).bin: $(BUILD)/$(PROJECT).elf
	$(OBJCOPY) -O binary $< $@
size: $(BUILD)/$(PROJECT).elf
	$(PREFIX)size $<
flash: all
	openocd -f openocd.cfg -c "program $(BUILD)/$(PROJECT).elf verify reset exit"
