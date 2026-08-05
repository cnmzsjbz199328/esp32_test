#pragma once

/* 契约版本。规则见 docs/VERSIONING.md §3
 *   MAJOR：删除/改签名/改语义 —— 所有板必须同步修改
 *   MINOR：新增可选接口 —— 旧板不改也能编过
 */
#define BSP_API_VERSION_MAJOR   1
#define BSP_API_VERSION_MINOR   0

#include "bsp_caps.h"   /* 由 -I boards/<id> 提供 */

#if !defined(BSP_BOARD_ID) || !defined(BSP_BOARD_API_MAJOR)
#  error "boards/<id>/bsp_caps.h 缺少 BSP_BOARD_ID / BSP_BOARD_API_MAJOR 声明"
#endif

#if BSP_BOARD_API_MAJOR != BSP_API_VERSION_MAJOR
#  error "板级 BSP 与契约层主版本不匹配，请按 docs/VERSIONING.md §3.3 升级该板"
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* 供自检打印，让每一份串口日志都能自证来自哪块板的哪个版本 */
const char* bsp_version_string(void);   /* "lcd_085 v1.2.0 / api 1.0 / built Aug  5 2026" */

#ifdef __cplusplus
}
#endif
