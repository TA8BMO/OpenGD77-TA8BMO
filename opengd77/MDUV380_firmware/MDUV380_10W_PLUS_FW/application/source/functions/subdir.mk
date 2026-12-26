################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (14.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../application/source/functions/aprs.c \
../application/source/functions/fiveToneDecode.c \
../application/source/functions/dtmfDecode.c \
../application/source/functions/callLog.c \
../application/source/functions/voiceRecorder.c \
../application/source/functions/allModeTest.c \
../application/source/functions/allModeTestFrames.c \
../application/source/functions/link.c \
../application/source/functions/p25RxTest.c \
../application/source/functions/rfAirFramer.c \
../application/source/functions/rfAirSoftmodem.c \
../application/source/functions/rfImbeEnc.c \
../application/source/functions/rfMbeEst.c \
../application/source/functions/rfP25CallTx.c \
../application/source/functions/rfImbeDec.c \
../application/source/functions/rfImbeTab.c \
../application/source/functions/rfMbeDsp.c \
../application/source/functions/rfMbeQ.c \
../application/source/functions/rfMbeSynth.c \
../application/source/functions/rfMbeTab.c \
../application/source/functions/rfFecGolay.c \
../application/source/functions/rfHrc6000AirRx.c \
../application/source/functions/rfFecTrellis.c \
../application/source/functions/rfP25Follow.c \
../application/source/functions/rfP25Tsbk.c \
../application/source/functions/p25Trunk.c \
../application/source/functions/rfP25Rx.c \
../application/source/functions/rfP25Unit.c \
../application/source/functions/rfNxdn.c \
../application/source/functions/rfM17.c \
../application/source/functions/digModes.c \
../application/source/functions/rfCodec2.c \
../application/source/functions/rfCodec2Tab.c \
../application/source/functions/rfDstar.c \
../application/source/functions/rfYsf.c \
../application/source/functions/modeArena.c \
../application/source/functions/rfFecBch63.c \
../application/source/functions/rfFecGf64.c \
../application/source/functions/rfFecHamming.c \
../application/source/functions/rfFecRs63.c \
../application/source/functions/toneFinder.c \
../application/source/functions/morseDecode.c \
../application/source/functions/aprsDecode.c \
../application/source/functions/aprsAuto.c \
../application/source/functions/allMode.c \
../application/source/functions/rfModeHunt.c \
../application/source/functions/batteryTime.c \
../application/source/functions/netReminder.c \
../application/source/functions/scanPriority.c \
../application/source/functions/dmrAes.c \
../application/source/functions/ysfWiresx.c \
../application/source/functions/rfDmrAes.c \
../application/source/functions/aprsDigi.c \
../application/source/functions/aprsInbox.c \
../application/source/functions/dmrSms.c \
../application/source/functions/rptList.c \
../application/source/functions/sstv.c \
../application/source/functions/sstvGallery.c \
../application/source/functions/sstvSend.c \
../application/source/functions/calibration.c \
../application/source/functions/codeplug.c \
../application/source/functions/hotspot.c \
../application/source/functions/rxPowerSaving.c \
../application/source/functions/satellite.c \
../application/source/functions/settings.c \
../application/source/functions/sound.c \
../application/source/functions/ticks.c \
../application/source/functions/trx.c \
../application/source/functions/voicePrompts.c \
../application/source/functions/vox.c 

OBJS += \
./application/source/functions/aprs.o \
./application/source/functions/fiveToneDecode.o \
./application/source/functions/dtmfDecode.o \
./application/source/functions/callLog.o \
./application/source/functions/voiceRecorder.o \
./application/source/functions/allModeTest.o \
./application/source/functions/allModeTestFrames.o \
./application/source/functions/link.o \
./application/source/functions/p25RxTest.o \
./application/source/functions/rfAirFramer.o \
./application/source/functions/rfAirSoftmodem.o \
./application/source/functions/rfImbeEnc.o \
./application/source/functions/rfMbeEst.o \
./application/source/functions/rfP25CallTx.o \
./application/source/functions/rfImbeDec.o \
./application/source/functions/rfImbeTab.o \
./application/source/functions/rfMbeDsp.o \
./application/source/functions/rfMbeQ.o \
./application/source/functions/rfMbeSynth.o \
./application/source/functions/rfMbeTab.o \
./application/source/functions/rfFecGolay.o \
./application/source/functions/rfHrc6000AirRx.o \
./application/source/functions/rfFecTrellis.o \
./application/source/functions/rfP25Follow.o \
./application/source/functions/rfP25Tsbk.o \
./application/source/functions/p25Trunk.o \
./application/source/functions/rfP25Rx.o \
./application/source/functions/rfP25Unit.o \
./application/source/functions/rfNxdn.o \
./application/source/functions/rfM17.o \
./application/source/functions/digModes.o \
./application/source/functions/rfCodec2.o \
./application/source/functions/rfCodec2Tab.o \
./application/source/functions/rfDstar.o \
./application/source/functions/rfYsf.o \
./application/source/functions/modeArena.o \
./application/source/functions/rfFecBch63.o \
./application/source/functions/rfFecGf64.o \
./application/source/functions/rfFecHamming.o \
./application/source/functions/rfFecRs63.o \
./application/source/functions/toneFinder.o \
./application/source/functions/morseDecode.o \
./application/source/functions/aprsDecode.o \
./application/source/functions/aprsAuto.o \
./application/source/functions/allMode.o \
./application/source/functions/rfModeHunt.o \
./application/source/functions/batteryTime.o \
./application/source/functions/netReminder.o \
./application/source/functions/scanPriority.o \
./application/source/functions/dmrAes.o \
./application/source/functions/ysfWiresx.o \
./application/source/functions/rfDmrAes.o \
./application/source/functions/aprsDigi.o \
./application/source/functions/aprsInbox.o \
./application/source/functions/dmrSms.o \
./application/source/functions/rptList.o \
./application/source/functions/sstv.o \
./application/source/functions/sstvGallery.o \
./application/source/functions/sstvSend.o \
./application/source/functions/calibration.o \
./application/source/functions/codeplug.o \
./application/source/functions/hotspot.o \
./application/source/functions/rxPowerSaving.o \
./application/source/functions/satellite.o \
./application/source/functions/settings.o \
./application/source/functions/sound.o \
./application/source/functions/ticks.o \
./application/source/functions/trx.o \
./application/source/functions/voicePrompts.o \
./application/source/functions/vox.o 

C_DEPS += \
./application/source/functions/aprs.d \
./application/source/functions/fiveToneDecode.d \
./application/source/functions/dtmfDecode.d \
./application/source/functions/callLog.d \
./application/source/functions/voiceRecorder.d \
./application/source/functions/allModeTest.d \
./application/source/functions/allModeTestFrames.d \
./application/source/functions/link.d \
./application/source/functions/p25RxTest.d \
./application/source/functions/rfAirFramer.d \
./application/source/functions/rfAirSoftmodem.d \
./application/source/functions/rfImbeEnc.d \
./application/source/functions/rfMbeEst.d \
./application/source/functions/rfP25CallTx.d \
./application/source/functions/rfImbeDec.d \
./application/source/functions/rfImbeTab.d \
./application/source/functions/rfMbeDsp.d \
./application/source/functions/rfMbeQ.d \
./application/source/functions/rfMbeSynth.d \
./application/source/functions/rfMbeTab.d \
./application/source/functions/rfFecGolay.d \
./application/source/functions/rfHrc6000AirRx.d \
./application/source/functions/rfFecTrellis.d \
./application/source/functions/rfP25Follow.d \
./application/source/functions/rfP25Tsbk.d \
./application/source/functions/p25Trunk.d \
./application/source/functions/rfP25Rx.d \
./application/source/functions/rfP25Unit.d \
./application/source/functions/rfNxdn.d \
./application/source/functions/rfM17.d \
./application/source/functions/digModes.d \
./application/source/functions/rfCodec2.d \
./application/source/functions/rfCodec2Tab.d \
./application/source/functions/rfDstar.d \
./application/source/functions/rfYsf.d \
./application/source/functions/modeArena.d \
./application/source/functions/rfFecBch63.d \
./application/source/functions/rfFecGf64.d \
./application/source/functions/rfFecHamming.d \
./application/source/functions/rfFecRs63.d \
./application/source/functions/toneFinder.d \
./application/source/functions/morseDecode.d \
./application/source/functions/aprsDecode.d \
./application/source/functions/aprsAuto.d \
./application/source/functions/allMode.d \
./application/source/functions/rfModeHunt.d \
./application/source/functions/batteryTime.d \
./application/source/functions/netReminder.d \
./application/source/functions/scanPriority.d \
./application/source/functions/dmrAes.d \
./application/source/functions/ysfWiresx.d \
./application/source/functions/rfDmrAes.d \
./application/source/functions/aprsDigi.d \
./application/source/functions/aprsInbox.d \
./application/source/functions/dmrSms.d \
./application/source/functions/rptList.d \
./application/source/functions/sstv.d \
./application/source/functions/sstvGallery.d \
./application/source/functions/sstvSend.d \
./application/source/functions/calibration.d \
./application/source/functions/codeplug.d \
./application/source/functions/hotspot.d \
./application/source/functions/rxPowerSaving.d \
./application/source/functions/satellite.d \
./application/source/functions/settings.d \
./application/source/functions/sound.d \
./application/source/functions/ticks.d \
./application/source/functions/trx.d \
./application/source/functions/voicePrompts.d \
./application/source/functions/vox.d 


# Each subdirectory must supply rules for building sources it contributes
application/source/functions/%.o application/source/functions/%.su application/source/functions/%.cyclo: ../application/source/functions/%.c application/source/functions/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DUSE_HAL_DRIVER -DSTM32F405xx -DPLATFORM_MDUV380 -DLINK_EDITION -DPLATFORM_VARIANT_UV380_PLUS_10W -DNDEBUG -DDEBUG -c -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../application/include -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I../USB_DEVICE/Target -I../Drivers/CMSIS/Include -I../Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Middlewares/ST/STM32_USB_Device_Library/Class/CDC/Inc -I../USB_DEVICE/App -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS_V2 -I../Middlewares/ST/STM32_USB_Device_Library/Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../ -Os -ffunction-sections -fdata-sections -Wall -Wno-format -Wno-format-truncation -Wno-stringop-overflow -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"
application/source/functions/hotspot.o: ../application/source/functions/hotspot.c application/source/functions/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DUSE_HAL_DRIVER -DSTM32F405xx -DPLATFORM_MDUV380 -DLINK_EDITION -DPLATFORM_VARIANT_UV380_PLUS_10W -DNDEBUG -DDEBUG -c -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../application/include -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I../USB_DEVICE/Target -I../Drivers/CMSIS/Include -I../Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Middlewares/ST/STM32_USB_Device_Library/Class/CDC/Inc -I../USB_DEVICE/App -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS_V2 -I../Middlewares/ST/STM32_USB_Device_Library/Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../ -Os -ffunction-sections -fdata-sections -Wall -Wno-format -Wno-format-truncation -DGITVERSION=`git rev-parse --short HEAD || echo UNKNOWN` -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-application-2f-source-2f-functions

clean-application-2f-source-2f-functions:
	-$(RM) ./application/source/functions/aprs.cyclo ./application/source/functions/link.cyclo ./application/source/functions/aprs.d ./application/source/functions/aprs.o ./application/source/functions/aprs.su ./application/source/functions/link.su ./application/source/functions/calibration.cyclo ./application/source/functions/calibration.d ./application/source/functions/calibration.o ./application/source/functions/calibration.su ./application/source/functions/codeplug.cyclo ./application/source/functions/codeplug.d ./application/source/functions/codeplug.o ./application/source/functions/codeplug.su ./application/source/functions/hotspot.cyclo ./application/source/functions/hotspot.d ./application/source/functions/hotspot.o ./application/source/functions/hotspot.su ./application/source/functions/rxPowerSaving.cyclo ./application/source/functions/rxPowerSaving.d ./application/source/functions/rxPowerSaving.o ./application/source/functions/rxPowerSaving.su ./application/source/functions/satellite.cyclo ./application/source/functions/satellite.d ./application/source/functions/satellite.o ./application/source/functions/satellite.su ./application/source/functions/settings.cyclo ./application/source/functions/settings.d ./application/source/functions/settings.o ./application/source/functions/settings.su ./application/source/functions/sound.cyclo ./application/source/functions/sound.d ./application/source/functions/sound.o ./application/source/functions/sound.su ./application/source/functions/ticks.cyclo ./application/source/functions/ticks.d ./application/source/functions/ticks.o ./application/source/functions/ticks.su ./application/source/functions/trx.cyclo ./application/source/functions/trx.d ./application/source/functions/trx.o ./application/source/functions/trx.su ./application/source/functions/voicePrompts.cyclo ./application/source/functions/voicePrompts.d ./application/source/functions/voicePrompts.o ./application/source/functions/voicePrompts.su ./application/source/functions/vox.cyclo ./application/source/functions/vox.d ./application/source/functions/vox.o ./application/source/functions/vox.su ./application/source/functions/rfM17.cyclo ./application/source/functions/rfM17.d ./application/source/functions/rfM17.o ./application/source/functions/rfM17.su ./application/source/functions/digModes.cyclo ./application/source/functions/digModes.d ./application/source/functions/digModes.o ./application/source/functions/digModes.su ./application/source/functions/rfCodec2.cyclo ./application/source/functions/rfCodec2.d ./application/source/functions/rfCodec2.o ./application/source/functions/rfCodec2.su ./application/source/functions/rfCodec2Tab.cyclo ./application/source/functions/rfCodec2Tab.d ./application/source/functions/rfCodec2Tab.o ./application/source/functions/rfCodec2Tab.su ./application/source/functions/rfDstar.cyclo ./application/source/functions/rfDstar.d ./application/source/functions/rfDstar.o ./application/source/functions/rfDstar.su

.PHONY: clean-application-2f-source-2f-functions

