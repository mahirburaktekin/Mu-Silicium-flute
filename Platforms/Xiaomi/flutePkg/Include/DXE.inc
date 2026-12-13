  INF MdeModulePkg/Core/Dxe/DxeMain.inf
  INF MdeModulePkg/Universal/PCD/Dxe/Pcd.inf

  INF Binaries/flute/QcomPkg/Drivers/EnvDxe/EnvDxeEnhanced.inf

  INF MdeModulePkg/Universal/ReportStatusCodeRouter/RuntimeDxe/ReportStatusCodeRouterRuntimeDxe.inf
  INF MdeModulePkg/Universal/StatusCodeHandler/RuntimeDxe/StatusCodeHandlerRuntimeDxe.inf
  INF ArmPkg/Drivers/CpuDxe/CpuDxe.inf
  INF MdeModulePkg/Core/RuntimeDxe/RuntimeDxe.inf
  INF MdeModulePkg/Universal/SecurityStubDxe/SecurityStubDxe.inf

  INF Binaries/flute/QcomPkg/Drivers/ShmBridgeDxe/ShmBridgeDxeLA.inf
  INF Binaries/flute/QcomPkg/Drivers/TzDxe/ScmDxeCompat.inf
  INF Binaries/flute/QcomPkg/Drivers/TzDxe/TzDxeLA.inf

  INF MdeModulePkg/Universal/WatchdogTimerDxe/WatchdogTimer.inf
  INF MdeModulePkg/Universal/CapsuleRuntimeDxe/CapsuleRuntimeDxe.inf
  INF MdeModulePkg/Universal/Variable/RuntimeDxe/VariableRuntimeDxe.inf
  INF EmbeddedPkg/EmbeddedMonotonicCounter/EmbeddedMonotonicCounter.inf
  INF MdeModulePkg/Universal/ResetSystemRuntimeDxe/ResetSystemRuntimeDxe.inf
  INF EmbeddedPkg/RealTimeClockRuntimeDxe/RealTimeClockRuntimeDxe.inf
  INF EmbeddedPkg/MetronomeDxe/MetronomeDxe.inf
  INF MdeModulePkg/Universal/HiiDatabaseDxe/HiiDatabaseDxe.inf
  INF ArmPkg/Drivers/ArmGicDxe/ArmGicDxe.inf
  INF ArmPkg/Drivers/TimerDxe/TimerDxe.inf

  INF Binaries/flute/QcomPkg/Drivers/ChipInfoDxe/ChipInfoDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/PlatformInfoDxe/PlatformInfoDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/DALSYSDxe/DALSYSDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/HALIOMMUDxe/HALIOMMUDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/HWIODxe/HWIODxe.inf
  INF Binaries/flute/QcomPkg/Drivers/I2CDxe/I2CDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/TLMMDxe/DALTLMM.inf
  # PMIC: eng PmicDxe; protocol fn at 0x394c stubbed (touches a Gunyah-blocked SPMI channel at BDS).
  INF Binaries/flute/QcomPkg/Drivers/PmicDxe/PmicDxe.inf

  INF MdeModulePkg/Universal/DevicePathDxe/DevicePathDxe.inf

  INF Binaries/flute/MdeModulePkg/Universal/Disk/DiskIoDxe/DiskIoDxe.inf
  INF Binaries/flute/MdeModulePkg/Universal/Disk/PartitionDxe/PartitionDxe.inf

  INF FatPkg/EnhancedFatDxe/Fat.inf
  INF MdeModulePkg/Universal/Disk/UnicodeCollation/EnglishDxe/EnglishDxe.inf

  # UFS: only the sleep -> wakeup (SSU active) patch; the gear wakeup part breaks on this build.
  INF Binaries/flute/QcomPkg/Drivers/UFSDxe/UFSDxe.inf

  # Persist unlock/tamper state into the devinfo partition (see Drivers/VbStateDxe/README.md).
  # Persistent write; remove this line to disable. Placed after the storage stack so devinfo exists.
  INF flutePkg/Drivers/VbStateDxe/VbStateDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/CmdDbDxe/CmdDbDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/PwrUtilsDxe/PwrUtilsDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/RpmhDxe/RpmhDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/NpaDxe/NpaDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/ULogDxe/ULogDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/VcsDxe/VcsDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/ClockDxe/ClockDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/SPMIDxe/SPMIDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/ICBDxe/ICBDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/SmemDxe/SmemDxe.inf
  INF MdeModulePkg/Universal/BdsDxe/BdsDxe.inf

  # Disabled for bring-up (as on SM7635 asteroids): see README.
  # INF Binaries/flute/QcomPkg/Drivers/QcomChargerDxe/QcomChargerDxeLA.inf

  INF EmbeddedPkg/SimpleTextInOutSerial/SimpleTextInOutSerial.inf
  INF MdeModulePkg/Universal/PrintDxe/PrintDxe.inf
  INF MdeModulePkg/Universal/Console/ConPlatformDxe/ConPlatformDxe.inf
  INF MdeModulePkg/Universal/Console/ConSplitterDxe/ConSplitterDxe.inf
  INF MdeModulePkg/Universal/Console/GraphicsConsoleDxe/GraphicsConsoleDxe.inf

!if $(USE_CUSTOM_DISPLAY_DRIVER) == 1
  INF Binaries/flute/QcomPkg/Drivers/CPRDxe/CPRDxe.inf
!endif
  INF Binaries/flute/QcomPkg/Drivers/GpiDxe/GpiDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/SPIDxe/SPIDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/SdccDxe/SdccDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/FeatureEnablerDxe/FeatureEnablerDxe.inf

!if $(USE_CUSTOM_DISPLAY_DRIVER) == 1
  INF Binaries/flute/QcomPkg/Drivers/DisplayDxe/DisplayDxe.inf
!else
  INF SiliciumPkg/Drivers/SimpleFbDxe/SimpleFbDxe.inf
!endif

  INF Binaries/flute/QcomPkg/Drivers/ButtonsDxe/ButtonsDxe.inf
  # Disabled for bring-up (as on SM7635 asteroids): see README.
  # INF Binaries/flute/QcomPkg/Drivers/ChargerExDxe/ChargerExDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/IPCCDxe/IPCCDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/Smp2pDxe/Smp2pDxe.inf
  #INF Binaries/flute/QcomPkg/Drivers/GLinkDxe/GLinkDxe.inf
  # Disabled for bring-up (as on SM7635 asteroids): see README.
  # INF Binaries/flute/QcomPkg/Drivers/PmicGlinkDxe/PmicGlinkDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/UsbPwrCtrlDxe/UsbPwrCtrlDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/TsensDxe/TsensDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/LimitsDxe/LimitsDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/DDRInfoDxe/DDRInfoDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/UsbfnDwc3Dxe/UsbfnDwc3Dxe.inf

  INF MdeModulePkg/Bus/Usb/UsbBusDxe/UsbBusDxe.inf
  INF MdeModulePkg/Bus/Usb/UsbKbDxe/UsbKbDxe.inf
  INF MdeModulePkg/Bus/Usb/UsbMassStorageDxe/UsbMassStorageDxe.inf

  INF Binaries/flute/QcomPkg/Drivers/UsbMsdDxe/UsbMsdDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/UsbDeviceDxe/UsbDeviceDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/UsbConfigDxe/UsbConfigDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/UsbInitDxe/UsbInitDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/UCDxe/UCDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/RNGDxe/RngDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/PILDxe/PILDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/PILProxyDxe/PILProxyDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/SPSSDxe/SPSSDxe.inf
  INF Binaries/flute/QcomPkg/Drivers/SSRDxe/SSRDxe.inf
