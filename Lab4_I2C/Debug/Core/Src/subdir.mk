################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (11.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Core/Src/board.c \
../Core/Src/controller.c \
../Core/Src/i2c.c \
../Core/Src/i2c_link.c \
../Core/Src/lsm6dsl.c \
../Core/Src/main.c \
../Core/Src/protocol.c \
../Core/Src/responder.c \
../Core/Src/syscalls.c \
../Core/Src/system_stm32l4xx.c \
../Core/Src/term.c \
../Core/Src/uart.c 

OBJS += \
./Core/Src/board.o \
./Core/Src/controller.o \
./Core/Src/i2c.o \
./Core/Src/i2c_link.o \
./Core/Src/lsm6dsl.o \
./Core/Src/main.o \
./Core/Src/protocol.o \
./Core/Src/responder.o \
./Core/Src/syscalls.o \
./Core/Src/system_stm32l4xx.o \
./Core/Src/term.o \
./Core/Src/uart.o 

C_DEPS += \
./Core/Src/board.d \
./Core/Src/controller.d \
./Core/Src/i2c.d \
./Core/Src/i2c_link.d \
./Core/Src/lsm6dsl.d \
./Core/Src/main.d \
./Core/Src/protocol.d \
./Core/Src/responder.d \
./Core/Src/syscalls.d \
./Core/Src/system_stm32l4xx.d \
./Core/Src/term.d \
./Core/Src/uart.d 


# Each subdirectory must supply rules for building sources it contributes
Core/Src/%.o Core/Src/%.su Core/Src/%.cyclo: ../Core/Src/%.c Core/Src/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DSTM32 -DSTM32L4PLUS -DSTM32L4S5VITx -DSTM32L4S5xx -c -I"C:/Interfacing/workspace/Lab4_I2C/Core/Inc" -I"C:/Interfacing/workspace/Lab4_I2C/Drivers/CMSIS/Include" -I"C:/Interfacing/workspace/Lab4_I2C/Drivers/CMSIS/Device/ST/STM32L4xx/Include" -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Core-2f-Src

clean-Core-2f-Src:
	-$(RM) ./Core/Src/board.cyclo ./Core/Src/board.d ./Core/Src/board.o ./Core/Src/board.su ./Core/Src/controller.cyclo ./Core/Src/controller.d ./Core/Src/controller.o ./Core/Src/controller.su ./Core/Src/i2c.cyclo ./Core/Src/i2c.d ./Core/Src/i2c.o ./Core/Src/i2c.su ./Core/Src/i2c_link.cyclo ./Core/Src/i2c_link.d ./Core/Src/i2c_link.o ./Core/Src/i2c_link.su ./Core/Src/lsm6dsl.cyclo ./Core/Src/lsm6dsl.d ./Core/Src/lsm6dsl.o ./Core/Src/lsm6dsl.su ./Core/Src/main.cyclo ./Core/Src/main.d ./Core/Src/main.o ./Core/Src/main.su ./Core/Src/protocol.cyclo ./Core/Src/protocol.d ./Core/Src/protocol.o ./Core/Src/protocol.su ./Core/Src/responder.cyclo ./Core/Src/responder.d ./Core/Src/responder.o ./Core/Src/responder.su ./Core/Src/syscalls.cyclo ./Core/Src/syscalls.d ./Core/Src/syscalls.o ./Core/Src/syscalls.su ./Core/Src/system_stm32l4xx.cyclo ./Core/Src/system_stm32l4xx.d ./Core/Src/system_stm32l4xx.o ./Core/Src/system_stm32l4xx.su ./Core/Src/term.cyclo ./Core/Src/term.d ./Core/Src/term.o ./Core/Src/term.su ./Core/Src/uart.cyclo ./Core/Src/uart.d ./Core/Src/uart.o ./Core/Src/uart.su

.PHONY: clean-Core-2f-Src

