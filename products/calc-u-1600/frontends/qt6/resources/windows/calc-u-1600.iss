; The Calc-U-1600 Windows installer: the library's installer of a Qt6 app
; (library/qt6/windows/CalcUApp.iss) with the product's name, ProgID and
; preset extensions. The version comes from the root project's
; build/release tree, generated/Version.iss of the Qt6 app's folder in it,
; itself from frontends/qt6/CMakeLists.txt's APP_VERSION.

#define AppName "Calc-U-1600"
#define AppProgId "CalcU1600.Preset"
#include "..\..\..\..\..\..\build\release\products\calc-u-1600\frontends\qt6\generated\Version.iss"
#include "..\..\..\..\..\..\library\qt6\windows\CalcUApp.iss"

[Registry]
; Open the presets of every model with Calc-U-1600.
; generated: models (tools/gen_models.py)
Root: HKA; Subkey: "Software\Classes\.pc1500"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1500a"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1500d"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1501"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1600"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1403h"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1403"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1401"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1402"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1421"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1360"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1261"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1460"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1350"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1350j"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.pc1475"; ValueType: string; ValueData: "{#AppProgId}"; Flags: uninsdeletevalue
; end generated
