/**
 * @file    app_calib.h
 * @brief   采样标定 —— Flash 标定值加载与在线标定流程
 * @author  keith.gao
 * @date    2026-11-16
 * @version 1.0
 * @note    标定过程通过 J-Link 修改 CalliParas 触发, 保存后自动复位
 */
#ifndef __APP_CALIB_H
#define __APP_CALIB_H

#include "main.h"
#include "data_types.h"

void App_Calib_Load(void);
void App_Calib_Run(void);

#endif
