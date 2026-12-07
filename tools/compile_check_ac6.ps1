# 编译验证脚本: 用 Keil MDK 自带的 armclang 编译工程全部源码
$root = 'C:\Users\11270\Desktop\DPS'
$ac   = 'C:\Keil_v5\ARM\ARMCLANG\bin\armclang.exe'

$inc = @(
  "$root\boards\F334\Core\Inc",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Inc\Legacy",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Inc",
  "$root\boards\F334\Drivers\CMSIS\Device\ST\STM32F3xx\Include",
  "$root\boards\F334\Drivers\CMSIS\Include",
  "$root\boards\F334\bsp_impl",
  "$root\boards\F334\board_cfg",
  "$root\app", "$root\bsp", "$root\common", "$root\control", "$root\drivers", "$root\third_party"
) | ForEach-Object { "-I$_" }

$srcs = @(
  "$root\app\app_calib.c", "$root\app\app_command.c", "$root\app\app_mode.c", "$root\app\app_scheduler.c",
  "$root\control\dps_core.c",
  "$root\boards\F334\bsp_impl\bsp_adc.c", "$root\boards\F334\bsp_impl\bsp_comm.c",
  "$root\boards\F334\bsp_impl\bsp_isr.c", "$root\boards\F334\bsp_impl\bsp_pwm.c",
  "$root\boards\F334\bsp_impl\bsp_storage.c", "$root\boards\F334\bsp_impl\bsp_time.c",
  "$root\boards\F334\bsp_impl\bsp_watchdog.c", "$root\boards\F334\board_cfg\board.c",
  "$root\boards\F334\Core\Src\main.c", "$root\boards\F334\Core\Src\gpio.c",
  "$root\boards\F334\Core\Src\adc.c", "$root\boards\F334\Core\Src\can.c",
  "$root\boards\F334\Core\Src\dma.c", "$root\boards\F334\Core\Src\hrtim.c",
  "$root\boards\F334\Core\Src\i2c.c", "$root\boards\F334\Core\Src\tim.c",
  "$root\boards\F334\Core\Src\usart.c", "$root\boards\F334\Core\Src\stm32f3xx_it.c",
  "$root\boards\F334\Core\Src\stm32f3xx_hal_msp.c", "$root\boards\F334\Core\Src\system_stm32f3xx.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_adc.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_adc_ex.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_can.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_cortex.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_dma.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_exti.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_flash.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_flash_ex.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_gpio.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_hrtim.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_i2c.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_i2c_ex.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_pwr.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_pwr_ex.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_rcc.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_rcc_ex.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_tim.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_tim_ex.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_uart.c",
  "$root\boards\F334\Drivers\STM32F3xx_HAL_Driver\Src\stm32f3xx_hal_uart_ex.c"
)

$out = "$env:TEMP\dps_build"
New-Item -ItemType Directory -Force -Path $out | Out-Null
Get-ChildItem $out -Filter '*.o' -EA SilentlyContinue | Remove-Item -Force

# -Wall 用于暴露潜在问题; 只统计 error
$flags = @('--target=arm-arm-none-eabi','-mcpu=cortex-m4','-mfpu=fpv4-sp-d16','-mfloat-abi=hard',
           '-DSTM32F334x8','-DUSE_HAL_DRIVER','-O2','-Wall','-Wextra','-c')

$fail = 0
$warn = 0
foreach ($s in $srcs) {
  $o = Join-Path $out ((Split-Path $s -Leaf) + '.o')
  $r = & $ac @flags $s -o $o @inc 2>&1
  if ($LASTEXITCODE -ne 0) {
    $fail++
    Write-Host "`n===== FAIL: $(Split-Path $s -Leaf) =====" -ForegroundColor Red
    $r | Select-Object -First 20 | ForEach-Object { "   $_" }
  } else {
    $w = ($r | Select-String -Pattern 'warning:').Count
    if ($w -gt 0) {
      $warn++
      Write-Host "`n--- warnings: $(Split-Path $s -Leaf) ($w) ---" -ForegroundColor Yellow
      $r | Select-String -Pattern 'warning:' | Select-Object -First 8 | ForEach-Object { "   " + $_.Line.Trim() }
    }
  }
}
Write-Host "`n================ RESULT ================" -ForegroundColor Cyan
Write-Host ("compiled OK : {0}/{1}" -f ($srcs.Count - $fail), $srcs.Count)
Write-Host ("with warnings: {0}" -f $warn)
if ($fail -eq 0) { Write-Host "ALL SOURCES COMPILE CLEAN" -ForegroundColor Green }
