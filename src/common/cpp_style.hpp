#pragma once

// ===========================================================================
// 项目语言风格约定
//
// 本文件由 CMake 以强制预包含（MSVC 的 /FI、GCC/Clang 的 -include）注入到
// F-TTML-Tool 主 target 的每个编译单元，因此**不需要在任何 .cpp 里手动 include**。
// 只对主 target 生效，不会污染 third_party/ElaWidgetTools 的上游代码。
//
// 一、逻辑运算使用语义关键字
//
//     and  而非 &&
//     or   而非 ||
//     not  而非 !
//
//   这三者是 C++ 标准定义的「替代记号（alternative tokens）」，属于语言关键字，
//   不需要任何头文件、也不需要宏。前提：
//     - 不能开 /Za（禁用语言扩展）—— 本项目用 /permissive-，不受影响
//     - 第三方 C 头文件里若存在名为 and / or / not 的标识符会冲突；
//       已确认 ferrous_opencc 与 lyric 的全部头文件均无此风险
//
// 二、elif
//
//   elif 不是标准 C++ 语法（标准写法是 else if），这里补一个宏。
//
//   注意：lyric 库内部也有同一份定义（src/lyric/utils/utils.hpp:20），
//   但那是它的实现细节。如果依赖它间接提供，一旦 include 链变化就会编译失败，
//   而报错指向的是一行看起来完全正常的 elif，极难排查。
//   所以这里用 #ifndef 保护，让本项目的定义独立于第三方库。
// ===========================================================================

#ifndef elif
#define elif else if
#endif
