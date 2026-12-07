# 缂栬瘧楠岃瘉鑴氭湰 (AC5 / armcc, 涓庡伐绋嬪疄闄呴厤缃竴鑷? uAC6=0, uC99=1, -O3 -Otime)
$root = 'C:\Users\11270\Desktop\DPS'
$acc  = 'C:\Keil_v5\ARM\ARMCC\bin\armcc.exe'
$asm  = 'C:\Keil_v5\ARM\ARMCC\bin\armasm.exe'
$al   = 'C:\Keil_v5\ARM\ARMCC\bin\armlink.exe'
$out  = "$env:TEMP\dps_ac5"
New-Item -ItemType Directory -Force -Path $out | Out-Null
Get-ChildItem $out -Filter '*.o' -EA SilentlyContinue | Remove-Item -Force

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

$fail = 0
foreach ($s in $srcs) {
  $o = Join-Path $out ((Split-Path $s -Leaf) + '.o')
  $r = & $acc --c99 --cpu=Cortex-M4.fp --apcs=interwork -c -O3 -Otime --split_sections `
        -DSTM32F334x8 -DUSE_HAL_DRIVER $s -o $o @inc 2>&1
  if ($LASTEXITCODE -ne 0) {
    $fail++
    Write-Host "`n===== FAIL: $(Split-Path $s -Leaf) =====" -ForegroundColor Red
    $r | Select-Object -First 20 | ForEach-Object { "   $_" }
  }
  $w = ($r | Select-String -Pattern 'Warning:').Count
  if ($w -gt 0) {
    Write-Host "`n--- warnings: $(Split-Path $s -Leaf) ---" -ForegroundColor Yellow
    $r | Select-String -Pattern 'Warning:' | Select-Object -First 6 | ForEach-Object { "   " + $_.Line.Trim() }
  }
}

Write-Host "`n--- startup ---" -ForegroundColor Cyan
& $asm --cpu=Cortex-M4.fp -o "$out\startup_stm32f334x8.o" "$root\boards\F334\MDK-ARM\startup_stm32f334x8.s" 2>&1 | ForEach-Object { "   $_" }

Write-Host "`n--- link ---" -ForegroundColor Cyan
$objs = Get-ChildItem $out -Filter '*.o' | ForEach-Object { $_.FullName }
& $al --cpu=Cortex-M4.fp --scatter="$root\boards\F334\MDK-ARM\stm32f334xx_flash.sct" `
     --info=totals --map --list="$out\dps.map" --output="$out\dps.axf" @objs 2>&1 | ForEach-Object { "   $_" }
$linkOk = ($LASTEXITCODE -eq 0)

Write-Host "`n================ RESULT (AC5) ================" -ForegroundColor Cyan
Write-Host ("compiled OK : {0}/{1}" -f ($srcs.Count - $fail), $srcs.Count)
Write-Host ("link        : {0}" -f $(if ($linkOk) { 'OK' } else { 'FAILED' }))
if (Test-Path "$out\dps.map") {
  Select-String -Path "$out\dps.map" -Pattern 'Load Region LR_IROM1|Execution Region RW_IRAM1|Total RO  Size|Total RW  Size|Total ROM Size' |
    ForEach-Object { "   " + $_.Line.Trim() }
}
if (($fail -eq 0) -and $linkOk) { Write-Host "ALL SOURCES COMPILE + LINK CLEAN (AC5)" -ForegroundColor Green }

