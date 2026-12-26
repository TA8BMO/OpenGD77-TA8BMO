################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (14.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../application/source/user_interface/menuAPRSOptions.c \
../application/source/user_interface/menuCalibration.c \
../application/source/user_interface/menuChannelDetails.c \
../application/source/user_interface/menuContactDetails.c \
../application/source/user_interface/menuContactList.c \
../application/source/user_interface/menuDisplayMenuList.c \
../application/source/user_interface/menuDisplayOptions.c \
../application/source/user_interface/menuFirmwareInfoScreen.c \
../application/source/user_interface/menuGPS.c \
../application/source/user_interface/menuUserManual.c \
../application/source/user_interface/menuChannelZone.c \
../application/source/user_interface/uiAbMode.c \
../application/source/user_interface/uiKeyShortcuts.c \
../application/source/user_interface/uiAprsAuto.c \
../application/source/user_interface/uiSstv.c \
../application/source/user_interface/uiDaily.c \
../application/source/user_interface/uiPage.c \
../application/source/user_interface/uiScanPriority.c \
../application/source/user_interface/uiDmrAes.c \
../application/source/user_interface/uiWiresx.c \
../application/source/user_interface/uiAprsDigi.c \
../application/source/user_interface/uiAprsInbox.c \
../application/source/user_interface/uiDmrSms.c \
../application/source/user_interface/uiRepeaters.c \
../application/source/user_interface/uiPalette.c \
../application/source/user_interface/uiDmrFinder.c \
../application/source/user_interface/uiFoxHunt.c \
../application/source/user_interface/uiHelp.c \
../application/source/user_interface/uiModern.c \
../application/source/user_interface/uiModernScreens.c \
../application/source/user_interface/menuGeneralOptions.c \
../application/source/user_interface/menuLanguage.c \
../application/source/user_interface/menuLastHeard.c \
../application/source/user_interface/menuRSSIScreen.c \
../application/source/user_interface/menuRadioInfos.c \
../application/source/user_interface/menuRadioOptions.c \
../application/source/user_interface/menuDigitalModes.c \
../application/source/user_interface/menuSatelliteScreen.c \
../application/source/user_interface/menuSoundOptions.c \
../application/source/user_interface/menuSystem.c \
../application/source/user_interface/menuThemeOptions.c \
../application/source/user_interface/menuZoneList.c \
../application/source/user_interface/uiCPS.c \
../application/source/user_interface/uiChannelMode.c \
../application/source/user_interface/uiGlobals.c \
../application/source/user_interface/uiHotspot.c \
../application/source/user_interface/uiLocalisation.c \
../application/source/user_interface/uiLockScreen.c \
../application/source/user_interface/uiMessageBox.c \
../application/source/user_interface/uiNotification.c \
../application/source/user_interface/uiPowerOff.c \
../application/source/user_interface/uiPrivateCall.c \
../application/source/user_interface/uiSplashScreen.c \
../application/source/user_interface/uiTxScreen.c \
../application/source/user_interface/uiTxTgPcContactOwnId.c \
../application/source/user_interface/uiUtilities.c \
../application/source/user_interface/uiVFOMode.c 

OBJS += \
./application/source/user_interface/menuAPRSOptions.o \
./application/source/user_interface/menuCalibration.o \
./application/source/user_interface/menuChannelDetails.o \
./application/source/user_interface/menuContactDetails.o \
./application/source/user_interface/menuContactList.o \
./application/source/user_interface/menuDisplayMenuList.o \
./application/source/user_interface/menuDisplayOptions.o \
./application/source/user_interface/menuFirmwareInfoScreen.o \
./application/source/user_interface/menuGPS.o \
./application/source/user_interface/menuUserManual.o \
./application/source/user_interface/menuChannelZone.o \
./application/source/user_interface/uiAbMode.o \
./application/source/user_interface/uiKeyShortcuts.o \
./application/source/user_interface/uiAprsAuto.o \
./application/source/user_interface/uiSstv.o \
./application/source/user_interface/uiDaily.o \
./application/source/user_interface/uiPage.o \
./application/source/user_interface/uiScanPriority.o \
./application/source/user_interface/uiDmrAes.o \
./application/source/user_interface/uiWiresx.o \
./application/source/user_interface/uiAprsDigi.o \
./application/source/user_interface/uiAprsInbox.o \
./application/source/user_interface/uiDmrSms.o \
./application/source/user_interface/uiRepeaters.o \
./application/source/user_interface/uiPalette.o \
./application/source/user_interface/uiDmrFinder.o \
./application/source/user_interface/uiFoxHunt.o \
./application/source/user_interface/uiHelp.o \
./application/source/user_interface/uiModern.o \
./application/source/user_interface/uiModernScreens.o \
./application/source/user_interface/menuGeneralOptions.o \
./application/source/user_interface/menuLanguage.o \
./application/source/user_interface/menuLastHeard.o \
./application/source/user_interface/menuRSSIScreen.o \
./application/source/user_interface/menuRadioInfos.o \
./application/source/user_interface/menuRadioOptions.o \
./application/source/user_interface/menuDigitalModes.o \
./application/source/user_interface/menuSatelliteScreen.o \
./application/source/user_interface/menuSoundOptions.o \
./application/source/user_interface/menuSystem.o \
./application/source/user_interface/menuThemeOptions.o \
./application/source/user_interface/menuZoneList.o \
./application/source/user_interface/uiCPS.o \
./application/source/user_interface/uiChannelMode.o \
./application/source/user_interface/uiGlobals.o \
./application/source/user_interface/uiHotspot.o \
./application/source/user_interface/uiLocalisation.o \
./application/source/user_interface/uiLockScreen.o \
./application/source/user_interface/uiMessageBox.o \
./application/source/user_interface/uiNotification.o \
./application/source/user_interface/uiPowerOff.o \
./application/source/user_interface/uiPrivateCall.o \
./application/source/user_interface/uiSplashScreen.o \
./application/source/user_interface/uiTxScreen.o \
./application/source/user_interface/uiTxTgPcContactOwnId.o \
./application/source/user_interface/uiUtilities.o \
./application/source/user_interface/uiVFOMode.o 

C_DEPS += \
./application/source/user_interface/menuAPRSOptions.d \
./application/source/user_interface/menuCalibration.d \
./application/source/user_interface/menuChannelDetails.d \
./application/source/user_interface/menuContactDetails.d \
./application/source/user_interface/menuContactList.d \
./application/source/user_interface/menuDisplayMenuList.d \
./application/source/user_interface/menuDisplayOptions.d \
./application/source/user_interface/menuFirmwareInfoScreen.d \
./application/source/user_interface/menuGPS.d \
./application/source/user_interface/menuUserManual.d \
./application/source/user_interface/menuChannelZone.d \
./application/source/user_interface/uiAbMode.d \
./application/source/user_interface/uiKeyShortcuts.d \
./application/source/user_interface/uiAprsAuto.d \
./application/source/user_interface/uiSstv.d \
./application/source/user_interface/uiDaily.d \
./application/source/user_interface/uiPage.d \
./application/source/user_interface/uiScanPriority.d \
./application/source/user_interface/uiDmrAes.d \
./application/source/user_interface/uiWiresx.d \
./application/source/user_interface/uiAprsDigi.d \
./application/source/user_interface/uiAprsInbox.d \
./application/source/user_interface/uiDmrSms.d \
./application/source/user_interface/uiRepeaters.d \
./application/source/user_interface/uiPalette.d \
./application/source/user_interface/uiDmrFinder.d \
./application/source/user_interface/uiFoxHunt.d \
./application/source/user_interface/uiHelp.d \
./application/source/user_interface/uiModern.d \
./application/source/user_interface/uiModernScreens.d \
./application/source/user_interface/menuGeneralOptions.d \
./application/source/user_interface/menuLanguage.d \
./application/source/user_interface/menuLastHeard.d \
./application/source/user_interface/menuRSSIScreen.d \
./application/source/user_interface/menuRadioInfos.d \
./application/source/user_interface/menuRadioOptions.d \
./application/source/user_interface/menuDigitalModes.d \
./application/source/user_interface/menuSatelliteScreen.d \
./application/source/user_interface/menuSoundOptions.d \
./application/source/user_interface/menuSystem.d \
./application/source/user_interface/menuThemeOptions.d \
./application/source/user_interface/menuZoneList.d \
./application/source/user_interface/uiCPS.d \
./application/source/user_interface/uiChannelMode.d \
./application/source/user_interface/uiGlobals.d \
./application/source/user_interface/uiHotspot.d \
./application/source/user_interface/uiLocalisation.d \
./application/source/user_interface/uiLockScreen.d \
./application/source/user_interface/uiMessageBox.d \
./application/source/user_interface/uiNotification.d \
./application/source/user_interface/uiPowerOff.d \
./application/source/user_interface/uiPrivateCall.d \
./application/source/user_interface/uiSplashScreen.d \
./application/source/user_interface/uiTxScreen.d \
./application/source/user_interface/uiTxTgPcContactOwnId.d \
./application/source/user_interface/uiUtilities.d \
./application/source/user_interface/uiVFOMode.d 


# Each subdirectory must supply rules for building sources it contributes
application/source/user_interface/%.o application/source/user_interface/%.su application/source/user_interface/%.cyclo: ../application/source/user_interface/%.c application/source/user_interface/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DUSE_HAL_DRIVER -DSTM32F405xx -DPLATFORM_MDUV380 -DLINK_EDITION -DPLATFORM_VARIANT_UV380_PLUS_10W -DNDEBUG -DDEBUG -c -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../application/include -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I../USB_DEVICE/Target -I../Drivers/CMSIS/Include -I../Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Middlewares/ST/STM32_USB_Device_Library/Class/CDC/Inc -I../USB_DEVICE/App -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS_V2 -I../Middlewares/ST/STM32_USB_Device_Library/Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../ -Os -ffunction-sections -fdata-sections -Wall -Wno-format -Wno-format-truncation -Wno-stringop-overflow -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"
application/source/user_interface/menuFirmwareInfoScreen.o: ../application/source/user_interface/menuFirmwareInfoScreen.c application/source/user_interface/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DUSE_HAL_DRIVER -DSTM32F405xx -DPLATFORM_MDUV380 -DLINK_EDITION -DPLATFORM_VARIANT_UV380_PLUS_10W -DNDEBUG -DDEBUG -c -I../Middlewares/Third_Party/FreeRTOS/Source/include -I../application/include -I../Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM4F -I../USB_DEVICE/Target -I../Drivers/CMSIS/Include -I../Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Middlewares/ST/STM32_USB_Device_Library/Class/CDC/Inc -I../USB_DEVICE/App -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS_V2 -I../Middlewares/ST/STM32_USB_Device_Library/Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../ -Os -ffunction-sections -fdata-sections -Wall -Wno-format -Wno-format-truncation -DGITVERSION=`git rev-parse --short HEAD || echo UNKNOWN` -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-application-2f-source-2f-user_interface

clean-application-2f-source-2f-user_interface:
	-$(RM) ./application/source/user_interface/menuAPRSOptions.cyclo ./application/source/user_interface/menuAPRSOptions.d ./application/source/user_interface/menuAPRSOptions.o ./application/source/user_interface/menuAPRSOptions.su ./application/source/user_interface/menuCalibration.cyclo ./application/source/user_interface/menuCalibration.d ./application/source/user_interface/menuCalibration.o ./application/source/user_interface/menuCalibration.su ./application/source/user_interface/menuChannelDetails.cyclo ./application/source/user_interface/menuChannelDetails.d ./application/source/user_interface/menuChannelDetails.o ./application/source/user_interface/menuChannelDetails.su ./application/source/user_interface/menuContactDetails.cyclo ./application/source/user_interface/menuContactDetails.d ./application/source/user_interface/menuContactDetails.o ./application/source/user_interface/menuContactDetails.su ./application/source/user_interface/menuContactList.cyclo ./application/source/user_interface/menuContactList.d ./application/source/user_interface/menuContactList.o ./application/source/user_interface/menuContactList.su ./application/source/user_interface/menuDisplayMenuList.cyclo ./application/source/user_interface/menuDisplayMenuList.d ./application/source/user_interface/menuDisplayMenuList.o ./application/source/user_interface/menuDisplayMenuList.su ./application/source/user_interface/menuDisplayOptions.cyclo ./application/source/user_interface/menuDisplayOptions.d ./application/source/user_interface/menuDisplayOptions.o ./application/source/user_interface/menuDisplayOptions.su ./application/source/user_interface/menuFirmwareInfoScreen.cyclo ./application/source/user_interface/menuFirmwareInfoScreen.d ./application/source/user_interface/menuFirmwareInfoScreen.o ./application/source/user_interface/menuFirmwareInfoScreen.su ./application/source/user_interface/menuGPS.cyclo ./application/source/user_interface/menuGPS.d ./application/source/user_interface/menuGPS.o ./application/source/user_interface/menuGPS.su ./application/source/user_interface/menuGeneralOptions.cyclo ./application/source/user_interface/menuGeneralOptions.d ./application/source/user_interface/menuGeneralOptions.o ./application/source/user_interface/menuGeneralOptions.su ./application/source/user_interface/menuLanguage.cyclo ./application/source/user_interface/menuLanguage.d ./application/source/user_interface/menuLanguage.o ./application/source/user_interface/menuLanguage.su ./application/source/user_interface/menuLastHeard.cyclo ./application/source/user_interface/menuLastHeard.d ./application/source/user_interface/menuLastHeard.o ./application/source/user_interface/menuLastHeard.su ./application/source/user_interface/menuRSSIScreen.cyclo ./application/source/user_interface/menuRSSIScreen.d ./application/source/user_interface/menuRSSIScreen.o ./application/source/user_interface/menuRSSIScreen.su ./application/source/user_interface/menuRadioInfos.cyclo ./application/source/user_interface/menuRadioInfos.d ./application/source/user_interface/menuRadioInfos.o ./application/source/user_interface/menuRadioInfos.su ./application/source/user_interface/menuRadioOptions.cyclo ./application/source/user_interface/menuRadioOptions.d ./application/source/user_interface/menuRadioOptions.o ./application/source/user_interface/menuRadioOptions.su ./application/source/user_interface/menuDigitalModes.cyclo ./application/source/user_interface/menuDigitalModes.d ./application/source/user_interface/menuDigitalModes.o ./application/source/user_interface/menuDigitalModes.su ./application/source/user_interface/menuSatelliteScreen.cyclo ./application/source/user_interface/menuSatelliteScreen.d ./application/source/user_interface/menuSatelliteScreen.o ./application/source/user_interface/menuSatelliteScreen.su ./application/source/user_interface/menuSoundOptions.cyclo ./application/source/user_interface/menuSoundOptions.d ./application/source/user_interface/menuSoundOptions.o ./application/source/user_interface/menuSoundOptions.su ./application/source/user_interface/menuSystem.cyclo ./application/source/user_interface/menuSystem.d ./application/source/user_interface/menuSystem.o ./application/source/user_interface/menuSystem.su ./application/source/user_interface/menuThemeOptions.cyclo ./application/source/user_interface/menuThemeOptions.d ./application/source/user_interface/menuThemeOptions.o ./application/source/user_interface/menuThemeOptions.su ./application/source/user_interface/menuZoneList.cyclo ./application/source/user_interface/menuZoneList.d ./application/source/user_interface/menuZoneList.o ./application/source/user_interface/menuZoneList.su ./application/source/user_interface/uiCPS.cyclo ./application/source/user_interface/uiCPS.d ./application/source/user_interface/uiCPS.o ./application/source/user_interface/uiCPS.su ./application/source/user_interface/uiChannelMode.cyclo ./application/source/user_interface/uiChannelMode.d ./application/source/user_interface/uiChannelMode.o ./application/source/user_interface/uiChannelMode.su ./application/source/user_interface/uiGlobals.cyclo ./application/source/user_interface/uiGlobals.d ./application/source/user_interface/uiGlobals.o ./application/source/user_interface/uiGlobals.su ./application/source/user_interface/uiHotspot.cyclo ./application/source/user_interface/uiHotspot.d ./application/source/user_interface/uiHotspot.o ./application/source/user_interface/uiHotspot.su ./application/source/user_interface/uiLocalisation.cyclo ./application/source/user_interface/uiLocalisation.d ./application/source/user_interface/uiLocalisation.o ./application/source/user_interface/uiLocalisation.su ./application/source/user_interface/uiLockScreen.cyclo ./application/source/user_interface/uiLockScreen.d ./application/source/user_interface/uiLockScreen.o ./application/source/user_interface/uiLockScreen.su ./application/source/user_interface/uiMessageBox.cyclo ./application/source/user_interface/uiMessageBox.d ./application/source/user_interface/uiMessageBox.o ./application/source/user_interface/uiMessageBox.su ./application/source/user_interface/uiNotification.cyclo ./application/source/user_interface/uiNotification.d
	-$(RM) ./application/source/user_interface/uiNotification.o ./application/source/user_interface/uiNotification.su ./application/source/user_interface/uiPowerOff.cyclo ./application/source/user_interface/uiPowerOff.d ./application/source/user_interface/uiPowerOff.o ./application/source/user_interface/uiPowerOff.su ./application/source/user_interface/uiPrivateCall.cyclo ./application/source/user_interface/uiPrivateCall.d ./application/source/user_interface/uiPrivateCall.o ./application/source/user_interface/uiPrivateCall.su ./application/source/user_interface/uiSplashScreen.cyclo ./application/source/user_interface/uiSplashScreen.d ./application/source/user_interface/uiSplashScreen.o ./application/source/user_interface/uiSplashScreen.su ./application/source/user_interface/uiTxScreen.cyclo ./application/source/user_interface/uiTxScreen.d ./application/source/user_interface/uiTxScreen.o ./application/source/user_interface/uiTxScreen.su ./application/source/user_interface/uiTxTgPcContactOwnId.cyclo ./application/source/user_interface/uiTxTgPcContactOwnId.d ./application/source/user_interface/uiTxTgPcContactOwnId.o ./application/source/user_interface/uiTxTgPcContactOwnId.su ./application/source/user_interface/uiUtilities.cyclo ./application/source/user_interface/uiUtilities.d ./application/source/user_interface/uiUtilities.o ./application/source/user_interface/uiUtilities.su ./application/source/user_interface/uiVFOMode.cyclo ./application/source/user_interface/uiVFOMode.d ./application/source/user_interface/uiVFOMode.o ./application/source/user_interface/uiVFOMode.su

.PHONY: clean-application-2f-source-2f-user_interface

