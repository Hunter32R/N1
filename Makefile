TARGET     = zt-n1
BUILD      = build
CMSIS_DEV  = third_party/cmsis_device_f1
CMSIS_CORE = third_party/CMSIS_5/CMSIS/Core

CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy

SRCS = src/main.c \
       $(CMSIS_DEV)/Source/Templates/system_stm32f1xx.c
ASMS = $(CMSIS_DEV)/Source/Templates/gcc/startup_stm32f103xb.s

OBJS = $(patsubst %.c,$(BUILD)/%.o,$(SRCS)) $(patsubst %.s,$(BUILD)/%.o,$(ASMS))

CPU    = -mcpu=cortex-m3 -mthumb
CFLAGS = $(CPU) -std=gnu11 -Os -g -Wall -ffunction-sections -fdata-sections \
         -DSTM32F103xB -I$(CMSIS_DEV)/Include -I$(CMSIS_CORE)/Include
LDFLAGS = $(CPU) -T STM32F103XB_FLASH.ld -Wl,--gc-sections \
          -Wl,-Map=$(BUILD)/$(TARGET).map -specs=nano.specs -specs=nosys.specs

all: $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).bin $(BUILD)/$(TARGET).hex

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.s
	@mkdir -p $(dir $@)
	$(CC) $(CPU) -x assembler-with-cpp -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJS) STM32F103XB_FLASH.ld
	$(CC) $(OBJS) $(LDFLAGS) -o $@

%.bin: %.elf
	$(OBJCOPY) -O binary $< $@

%.hex: %.elf
	$(OBJCOPY) -O ihex $< $@

clean:
	rm -rf $(BUILD)

.PHONY: all clean
