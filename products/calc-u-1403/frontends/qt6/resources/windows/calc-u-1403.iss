; The Calc-U-1403 Windows installer: the library's installer of a Qt6 app
; (library/qt6/windows/CalcUApp.iss) with the product's name, ProgID and
; preset extensions. The version comes from the root project's
; build/release tree, generated/Version.iss of the Qt6 app's folder in it,
; itself from the product's CMakeLists.txt's APP_VERSION.

#define AppName "Calc-U-1403"
#define AppProgId "CalcU1403.Preset"
#include "..\..\..\..\..\..\build\release\products\calc-u-1403\frontends\qt6\generated\Version.iss"
#include "..\..\..\..\..\..\library\qt6\windows\CalcUApp.iss"

[Registry]
; Open .pc1403h / .pc1403 / .pc1401 / .pc1402 presets with Calc-U-1403.
Root: HKA; Subkey: "Software\Classes\.pc1403h"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1403"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1401"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1402"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
