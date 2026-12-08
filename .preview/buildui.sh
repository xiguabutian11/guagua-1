set -e
MSVC="C:/Program Files/Microsoft Visual Studio/18/Community/VC/Tools/MSVC/14.52.37025"
SDK="C:/Program Files (x86)/Windows Kits/10"
SDKV="10.0.22621.0"
QT="C:/Qt/6.11.1/msvc2022_64"
export INCLUDE="$MSVC/include;$SDK/Include/$SDKV/ucrt;$SDK/Include/$SDKV/um;$SDK/Include/$SDKV/shared;$SDK/Include/$SDKV/winrt;$QT/include;$QT/include/QtCore;$QT/include/QtGui;$QT/include/QtWidgets;$QT/include/QtSql"
export LIB="$MSVC/lib/x64;$SDK/Lib/$SDKV/ucrt/x64;$SDK/Lib/$SDKV/um/x64;$QT/lib"
export PATH="/c/Program Files/Microsoft Visual Studio/18/Community/VC/Tools/MSVC/14.52.37025/bin/Hostx64/x64:/c/Qt/6.11.1/msvc2022_64/bin:$PATH"
export MSYS2_ARG_CONV_EXCL="*"
export VSLANG=1033

cd "$(dirname "$0")/.."
mkdir -p .preview/uibuild

moc.exe guagua.h -o .preview/uibuild/moc_guagua.cpp -I. -I.preview/gen
rcc.exe guagua.qrc -o .preview/uibuild/qrc_guagua.cpp

CF="-nologo -c -utf-8 -EHsc -std:c++17 -Zc:__cplusplus -permissive- -MD -O1 -DNOMINMAX -DUNICODE -D_UNICODE -I. -I.preview/gen"

cl.exe $CF -Fo:.preview/uibuild/ \
    guagua.cpp GainDataReader.cpp SimDatabase.cpp HistoryPage.cpp \
    CrossSectionView.cpp DispersionChartView.cpp SinglePeriodView.cpp TubeSideView.cpp \
    .preview/previewui.cpp .preview/uibuild/moc_guagua.cpp .preview/uibuild/qrc_guagua.cpp

cl.exe -nologo .preview/uibuild/*.obj -Fe:.preview/uipreview.exe \
    -link /SUBSYSTEM:CONSOLE Qt6Widgets.lib Qt6Gui.lib Qt6Core.lib Qt6Sql.lib
