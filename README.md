```Sound/
├─ .idea/
│  ├─ .gitignore
│  ├─ Sound.iml
│  ├─ debugServers/
│  ├─ dictionaries/
│  ├─ editor.xml
│  ├─ misc.xml
│  ├─ modules.xml
│  ├─ vcs.xml
│  └─ workspace.xml
├─ .mxproject
├─ App/
│  ├─ Inc/
│  │  ├─ app_config.h
│  │  ├─ debug_uart.h
│  │  ├─ led.h
│  │  ├─ main_task.h
│  │  ├─ sound_detect.h
│  │  ├─ tdoa_localization.h
│  │  └─ ui_screen.h
│  └─ Src/
│     ├─ debug_uart.c
│     ├─ led.c
│     ├─ main_task.c
│     ├─ sound_detect.c
│     ├─ tdoa_localization.c
│     └─ ui_screen.c
├─ CMSIS-DSP/
│  ├─ .git/
│  ├─ .github/
│  ├─ .gitignore
│  ├─ AGENTS.md
│  ├─ ARM.CMSIS-DSP.pdsc
│  ├─ CMakeLists.txt
│  ├─ ComputeLibrary/
│  ├─ Documentation/
│  ├─ Examples/
│  ├─ Include/
│  ├─ LICENSE
│  ├─ MANIFEST.in
│  ├─ Ne10/
│  ├─ PrivateInclude/
│  ├─ PythonWrapper/
│  ├─ PythonWrapper_README.md
│  ├─ README.md
│  ├─ Scripts/
│  ├─ Source/
│  ├─ Testing/
│  ├─ cmsisdsp/
│  ├─ dsppp/
│  ├─ gen_pack.sh
│  ├─ overview/
│  ├─ pyproject.toml
│  ├─ setup.py
│  ├─ tools/
│  ├─ vcpkg-configuration.json
│  ├─ vcpkg-neon-configuration.json
│  └─ zephyr/
├─ CMakeLists.txt
├─ CMakePresets.json
├─ Core/
│  ├─ Inc/
│  │  ├─ adc.h
│  │  ├─ dma.h
│  │  ├─ gpio.h
│  │  ├─ i2c.h
│  │  ├─ main.h
│  │  ├─ stm32f1xx_hal_conf.h
│  │  ├─ stm32f1xx_it.h
│  │  └─ usart.h
│  └─ Src/
│     ├─ adc.c
│     ├─ dma.c
│     ├─ gpio.c
│     ├─ i2c.c
│     ├─ main.c
│     ├─ stm32f1xx_hal_msp.c
│     ├─ stm32f1xx_it.c
│     ├─ syscalls.c
│     ├─ sysmem.c
│     ├─ system_stm32f1xx.c
│     └─ usart.c
├─ Drivers/
│  ├─ CMSIS/
│  │  ├─ Device/
│  │  ├─ Include/
│  │  └─ LICENSE.txt
│  └─ STM32F1xx_HAL_Driver/
│     ├─ Inc/
│     ├─ LICENSE.txt
│     └─ Src/
├─ Lib/
│  ├─ Inc/
│  │  ├─ u8g2.h
│  │  ├─ u8g2_hal.h
│  │  └─ u8x8.h
│  └─ Src/
│     ├─ u8g2_*.c
│     ├─ u8log*.c
│     └─ u8x8_*.c
├─ STM32F103XX_FLASH.ld
├─ Sound.ioc
├─ build/
│  └─ Debug/
│     ├─ .cmake/
│     ├─ .gitignore
│     ├─ .ninja_deps
│     ├─ .ninja_log
│     ├─ CMSIS-DSP/
│     ├─ CMakeCache.txt
│     ├─ CMakeFiles/
│     ├─ Sound.elf
│     ├─ Sound.map
│     ├─ Testing/
│     ├─ build.ninja
│     ├─ cmake/
│     ├─ cmake_install.cmake
│     └─ compile_commands.json
├─ cmake/
│  ├─ gcc-arm-none-eabi.cmake
│  ├─ starm-clang.cmake
│  └─ stm32cubemx/
└─ startup_stm32f103xb.s```