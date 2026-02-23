#pragma once
//
// WPP tracing control GUID and flag definitions for EPS360.
// Provider GUID: {3D5C8A12-F4E7-4B9A-8D01-2E6C4F8A3B5D}
//
// tracewpp reads this header (via -cfgdir) to generate the per-source .tmh files.
// The .tmh files in src/ are no-op stubs used when WDK is not installed;
// they are superseded at build time by the real generated versions in $(IntDir).
//
// Manual trace session (cmd, elevated):
//   logman start eps360 -p {3D5C8A12-F4E7-4B9A-8D01-2E6C4F8A3B5D} 0xF 5 -ets
//   logman stop  eps360 -ets
//

#define WPP_CONTROL_GUIDS \
    WPP_DEFINE_CONTROL_GUID( \
        EPS360TraceGuid, \
        (3D5C8A12,F4E7,4B9A,8D,01,2E,6C,4F,8A,3B,5D), \
        WPP_DEFINE_BIT(TRACE_AV)   \
        WPP_DEFINE_BIT(TRACE_DLP)  \
        WPP_DEFINE_BIT(TRACE_FW)   \
        WPP_DEFINE_BIT(TRACE_EDR)  \
    )
