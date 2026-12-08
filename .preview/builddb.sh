set -e
MSVC="C:/Program Files/Microsoft Visual Studio/18/Community/VC/Tools/MSVC/14.51.36231"
SDK="C:/Program Files (x86)/Windows Kits/10"
SDKV="10.0.22621.0"
QT="C:/Qt/6.11.1/msvc2022_64"
export INCLUDE="$MSVC/include;$SDK/Include/$SDKV/ucrt;$SDK/Include/$SDKV/um;$SDK/Include/$SDKV/shared;$QT/include;$QT/include/QtCore;$QT/include/QtSql;$QT/include/QtGui;$QT/include/QtWidgets"
export LIB="$MSVC/lib/x64;$SDK/Lib/$SDKV/ucrt/x64;$SDK/Lib/$SDKV/um/x64;$QT/lib"
export PATH="/c/Program Files/Microsoft Visual Studio/18/Community/VC/Tools/MSVC/14.51.36231/bin/Hostx64/x64:/c/Qt/6.11.1/msvc2022_64/bin:$PATH"
export MSYS2_ARG_CONV_EXCL="*"
CF="-nologo -utf-8 -EHsc -std:c++17 -Zc:__cplusplus -permissive- -MD -O1 -I.. -I."
cl.exe $CF dbtest.cpp ../GainDataReader.cpp ../SimDatabase.cpp -Fe:dbtest.exe -link Qt6Sql.lib Qt6Core.lib
