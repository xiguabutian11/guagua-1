// Single definition point for all global variables declared in data_start.h
#include "SESAN1/DATA/data_start.h"

#ifndef NOMINMAX
#  define NOMINMAX
#endif
#include <windows.h>

SimProgress simProgress;

double com_fmin    = 1;
double hf          = 0.5;
double sweep_point = 4;

double minfre  = 8;
double maxfre  = 18;
double V       = 15000;
double Pout    = 1000;
double Gain    = 30;
double mostpin = 0.001;  // recomputed by applySimulationParams()

double guanzi_type = 1;
double bestV = 0;

double Vjiange  = 4;
double Vcha     = 200;
double V_change = 1000;

// ====================== 项目根定位（运行期，不写死绝对路径） ======================
// 从 exe 所在目录向上逐级查找，第一个「同时含 TAUAUTO 与 project_5」的目录即项目根。
// 因此在 Debug / Release / 换盘符 / 换机器 等情形下都不用改代码。
static bool isDirA(const std::string& p)
{
    const DWORD a = GetFileAttributesA(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::string detectProjectRoot()
{
    char buf[MAX_PATH] = { 0 };
    const DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    std::string dir = (n > 0 && n < MAX_PATH) ? std::string(buf, n) : std::string();
    const size_t slash = dir.find_last_of("\\/");
    if (slash != std::string::npos) dir.erase(slash);

    for (int up = 0; up < 5 && !dir.empty(); ++up) {
        if (isDirA(dir + "/TAUAUTO") && isDirA(dir + "/project_5"))
            return dir;
        const size_t s = dir.find_last_of("\\/");
        if (s == std::string::npos) break;
        dir.erase(s);
    }

    char cwd[MAX_PATH] = { 0 };          // 兜底：当前工作目录
    if (GetCurrentDirectoryA(MAX_PATH, cwd) != 0) return std::string(cwd);
    return std::string(".");
}

const std::string kProjectRoot = detectProjectRoot();

std::string TAUAUTO_PATH = kProjectRoot + "/TAUAUTO/SESAN1/SESAN";
std::string Projectpath  = kProjectRoot + "/project_5";

std::string inputPath   = TAUAUTO_PATH + "/input.txt";
std::string outputPath  = TAUAUTO_PATH + "/output.txt";
std::string paramFile   = TAUAUTO_PATH + "/input.txt";
std::string workpath    = TAUAUTO_PATH;

std::string basePath     = Projectpath + "/interaction_1";
std::string dispdatapath = basePath + "/tubeData/dispData.json";
std::string tubeDataPath = basePath + "/tubeData/tubeData.json";
std::string magDataPath  = basePath + "/tubeData/magData.json";
std::string beamDataPath = basePath + "/tubeData/beamData.json";
std::string jsonPath     = basePath + "/calSetting.json";
std::string lossDataPath = basePath + "/tubeData/lossData.json";
