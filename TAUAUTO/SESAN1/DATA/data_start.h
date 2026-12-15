#pragma once
#include <iostream>
#include <string>
#include <vector>

// ====================== Real-time progress struct ======================
// Written by simulation thread, read by GUI QTimer polling
struct SimProgress {
    // Structure params (from LXjiegou)
    double Ra = 0, Rb = 0, L = 0, Rc = 0, Rg = 0;  // all in mm
    double width = 0;   // vane width  (jiegou.del)
    double angle = 0;   // vane angle  (jiegou.fir)
    // Optimization state
    double bestV = 0;
    double tubeLength = 0;
    double tubeType = 1;
    // Cut-off & attenuation (jieduan)
    double L_cut1 = 0, L_cut2 = 0;     // cut positions (mm)
    double att1_A = 0, att1_B = 0;     // cut1 attenuation left  (A-B)
    double att1_C = 0, att1_D = 0;     // cut1 attenuation right (C-D)
    double att2_A = 0, att2_B = 0;     // cut2 attenuation left  (A-B)
    double att2_C = 0, att2_D = 0;     // cut2 attenuation right (C-D)
    // Progress
    int    stage = 0;
    bool   running = false;
};
extern SimProgress simProgress;

// ====================== SimulationParams struct ======================
// Filled by Qt GUI, passed to runSimulation()
struct SimulationParams {
    double minfre = 8;
    double maxfre = 10;
    double V = 10000;
    double Pout = 500;
    double Gain = 30;
    double sweep_point = 10;
    double Vcha = 200;
    double V_change = 1000;
    double Vjiange = 5;
    double com_fmin = 1;
    double hf = 0.5;
    // Empty = keep the global values (resolved at runtime by detectProjectRoot())
    std::string TAUAUTO_PATH;
    std::string Projectpath;
    // Jump strategy chosen on the GUI page (replaces the mid-run MessageBox prompt)
    //   0 = skip jump optimization, 1 = run single-jump optimization
    int jumpMode = 0;
    // Jump schemes (GUI "jump settings" page): each entry = one jump-point group.
    // Image sequence numbers are generated in order as 1, 2, 3... in main.cpp
    std::vector<std::vector<int>> jumpTasks;
};

// Locate the project root by walking up from the exe until a dir holding both
// TAUAUTO and project_5 is found
std::string detectProjectRoot();

// ====================== Global variable declarations ======================
// Defined in data_globals.cpp
extern double com_fmin;
extern double hf;
extern double sweep_point;

extern double minfre;
extern double maxfre;
extern double V;
extern double Pout;
extern double Gain;
extern double mostpin;

extern double guanzi_type;
extern double bestV;

extern double Vjiange;
extern double Vcha;
extern double V_change;

extern std::string TAUAUTO_PATH;
extern std::string Projectpath;

extern std::string inputPath;
extern std::string outputPath;
extern std::string paramFile;
extern std::string workpath;
extern std::string basePath;
extern std::string dispdatapath;
extern std::string tubeDataPath;
extern std::string magDataPath;
extern std::string beamDataPath;
extern std::string jsonPath;
extern std::string lossDataPath;

// ====================== Utility functions ======================
inline void recomputePaths() {
    inputPath  = TAUAUTO_PATH + "/input.txt";
    outputPath = TAUAUTO_PATH + "/output.txt";
    paramFile  = TAUAUTO_PATH + "/input.txt";
    workpath   = TAUAUTO_PATH;
    basePath   = Projectpath + "/interaction_1";
    dispdatapath = basePath + "/tubeData/dispData.json";
    tubeDataPath = basePath + "/tubeData/tubeData.json";
    magDataPath  = basePath + "/tubeData/magData.json";
    beamDataPath = basePath + "/tubeData/beamData.json";
    jsonPath     = basePath + "/calSetting.json";
    lossDataPath = basePath + "/tubeData/lossData.json";
}

inline void applySimulationParams(const SimulationParams& p) {
    minfre      = p.minfre;
    maxfre      = p.maxfre;
    V           = p.V;
    Pout        = p.Pout;
    Gain        = p.Gain;
    sweep_point = p.sweep_point;
    Vcha        = p.Vcha;
    V_change    = p.V_change;
    Vjiange     = p.Vjiange;
    com_fmin    = p.com_fmin;
    hf          = p.hf;
    // Only override when provided; the GUI leaves these empty on purpose
    if (!p.TAUAUTO_PATH.empty()) TAUAUTO_PATH = p.TAUAUTO_PATH;
    if (!p.Projectpath.empty())  Projectpath  = p.Projectpath;
    mostpin     = Pout / pow(10, Gain / 10);
    recomputePaths();
}

inline int getPeakStartIdx(int totalPoints) {
    double lastAttD = simProgress.att2_D > 0 ? simProgress.att2_D
                    : simProgress.att1_D > 0 ? simProgress.att1_D : 0;
    if (lastAttD <= 0 || simProgress.tubeLength <= 0) return 0;
    int idx = (int)(lastAttD / simProgress.tubeLength * totalPoints) + 10;
    return (idx >= totalPoints) ? totalPoints - 1 : idx;
}
