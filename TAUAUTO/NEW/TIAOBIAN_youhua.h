#pragma once
#include "../TAU.h"


struct SweepData
{
	double fre;
	double gain;
	double outpower;
};

struct SpeedPoint
{
	int index;      // 原始点的位置 i
	double value;   // 速度值
};

struct SweepStat
{
    // 增益
    double gain_max;
    double gain_mean;
    double gain_discrete;
    double gain_std;

    // 输出功率
    double power_max;
    double power_mean;
    double power_discrete;
    double power_std;
};

//扫频函数
vector<SweepData> fre_sweep(double dot_numble,double work_V, L_YOUHUA L) ; 

//互作用计算，得出归一化速度数据组
vector<double> Get_speed(double fre, double pin, double voltage);  

//对归一化数据组进行提取，阈值为截断后平均差值的一半，点的个数为need确认
vector<SpeedPoint> Speed_need(const vector<double>& speed, double endcut_percent, int need);  


//把扫频数据保存并调用python画图
void plotWithPython(const vector<SweepData>& data, int index);   

//均匀扫频数据与跳变扫频数据对比，算分
double tiaobian_score(const vector<SweepData>& junyun, const vector<SweepData>& tiaobian); 

//算分函数里面的子函数，计算扫频数据的统计量
SweepStat calcSweepStat(const vector<SweepData>& data); 

//N个跳变点的模式，返回扫频数据,indexes是需要测试的点在need_speed中的位置与跳变对应数量，get_point是need_speed的点数，xiuzheng是对位置处电子速度的微调参数，TuPian_numble是图片编号，indexes里的值要小于get_point，确保不会越界
vector<SweepData> N_tiaobian(LXjiegou jiegou, double cut_percent, vector<double> guanzi_speed, L_YOUHUA LL
    , vector<int> indexes, double get_point, double xiuzheng, double TuPian_numble
);

//数据导出
void writeDataToFile(
    const std::string& filename,
    LXjiegou jiegou,
    double L,
    jieduan LL,
    jieduan LL2,
    const std::vector<SweepData>& sweep_data  // 扫频数据（核心改动）
);

void saveJumpPointsToTxt(
    const vector<int>& bestIndexes,
    const vector<SpeedPoint>& need_speed_1,
    int totalPoint,
    double tubeLen,
    double pitchL,
    const string& filename );