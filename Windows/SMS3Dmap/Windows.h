#pragma once

// 步骤1：在包含Windows头文件前，临时重命名或屏蔽冲突的byte定义
#define _NO_BASE_TYPES // 某些Windows头文件用此宏跳过基础类型定义
#define byte windows_byte // 将冲突的byte重命名
#define NOMINMAX         // 阻止 windows.h 及其子头文件定义 min/max 宏

// 步骤2：包含冲突的Windows头文件
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#undef min
#undef max

// 步骤3：恢复原始定义，避免影响后续代码
#undef byte
#undef _NO_BASE_TYPES