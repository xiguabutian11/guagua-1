#include "TIAOBIAN_youhua.h"


vector<SweepData> fre_sweep(double dot_numble, double work_V, L_YOUHUA L)
{
    vector<SweepData> sweepResults;

    // 生成所有频率点数组
    vector<double> freList;
 
    double new_minfre = minfre ;
    double new_maxfre = maxfre ;

    double jiange = (new_maxfre - new_minfre) / (dot_numble - 1);
    for (int i = 0; i < dot_numble; i++)
    {
        double fre = new_minfre + i * jiange;
        freList.push_back(fre);
    }

    // 批量并行寻找最优Pin（一次仿真跑所有频率）
    vector<SaturationResult> batchResults = best_pin2(freList, work_V, L.optimalPin, L.tubeLength);

    sort(batchResults.begin(), batchResults.end(), [](const SaturationResult& a, const SaturationResult& b) {
        return a.workfre < b.workfre;
        });

    // 组装最终输出
    for (auto& res : batchResults)
    {
        double now_gain = 10 * log10(res.maxOutputPower / res.optimalPin);
        sweepResults.push_back({ res.workfre, now_gain, res.maxOutputPower });
    }

    return sweepResults;
}

vector<double> Get_speed(double fre, double pin, double voltage)
{
    vector<double> speed;
    datachange::changecalsetting("frequency", fre);
    datachange::changecalsetting("pin", pin);
    datachange::changecalsetting("v1", voltage);

    filesystem::path projectPath = Projectpath;
    usrData& data = usrData::getInstance();

    // -------------- 执行计算 --------------
    if (!projManage::openProj(projectPath.string())) {
        for (auto& msg : data.curCalGroup.message) {
            cerr << msg.str << endl;
        }
    }

    calculation::seqCalculate();
    calculation::waitForAllTasks();

    // -------------- 只提取 speed --------------
    for (auto& seq : data.curCalGroup.res.reses) {
        for (auto& res : seq.second) {
            if (!res.result.speed.empty()) {
                speed = res.result.speed;
            }
        }
    }

    // -------------- 返回速度数组 --------------
    return speed;
}

vector<SpeedPoint> Speed_need(const vector<double>& speed, double endcut_percent, int need)
{
    vector<SpeedPoint> filtered;
    int total = (int)speed.size();

    if (total < 10)
        return filtered;

    // 1. 截取 endcut 之后的段
    vector<SpeedPoint> after_cut;
    for (int i = 0; i < total; ++i)
    {
        double pos = (double)i / (total - 1);
        if (pos > endcut_percent)
        {
            after_cut.push_back({ i, speed[i] });
        }
    }

    // 打印截取后的点
    int M = (int)after_cut.size();
    //for (int i = 0; i < M; i++)
    //{
    //    std::cout << "Point: " << after_cut[i].index << ", Speed: " << after_cut[i].value << std::endl;
    //}

    if (M < 2)
        return after_cut;

    // 2. 计算所有差值，求全局平均
    vector<double> delta;
    double sum_delta = 0;

    for (int i = 0; i < M - 1; ++i)
    {
        double d = after_cut[i].value - after_cut[i + 1].value;
        delta.push_back(d);
        sum_delta += d;
    }

    double avg_delta = sum_delta / delta.size();
    double threshold = avg_delta * 0.5;    // 全局平均值的一半

    // 3. 找第一个超过阈值的位置（下降沿开始）
    int local_start = 0;
    for (int i = 0; i < (int)delta.size(); ++i)
    {
        if (delta[i] > threshold)
        {
            local_start = i + 1;
            break;
        }
    }

    // 4. 从开始点向后取
    for (int i = local_start; i < M; ++i)
    {
        filtered.push_back(after_cut[i]);
    }

    // 5. 均匀取 need 个点
    vector<SpeedPoint> result;
    int N = (int)filtered.size();

    if (N <= need)
        return filtered;

    int interval = N / need;
    for (int k = 0; k < need; ++k)
    {
        int idx = k * interval;
        if (idx < N)
            result.push_back(filtered[idx]);
    }

    return result;
}


void plotWithPython(const vector<SweepData>& data, int index)
{
    
    CreateDirectoryA("tiaobian_try", NULL);

    
    char filename[256];
    sprintf_s(filename, sizeof(filename), "tiaobian_try/sweep_data_%d.txt", index);

    ofstream f(filename);
    for (const auto& d : data) {
        f << d.fre << " " << d.gain << " " << d.outpower << endl;
    }
    f.close();

    
    string cmd = "python " + TAUAUTO_PATH + "/plot_sweep.py ";
    cmd += filename;
    cmd += " ";
    cmd += to_string(index);

    system(cmd.c_str());
}


SweepStat calcSweepStat(const vector<SweepData>& data)
{
    SweepStat st{};
    int n = (int)data.size();

    if (n == 0) return st;

    // 最大值
    st.gain_max = data[0].gain;
    st.power_max = data[0].outpower;

    for (int i = 1; i < n; ++i)
    {
        if (data[i].gain > st.gain_max)
            st.gain_max = data[i].gain;
        if (data[i].outpower > st.power_max)
            st.power_max = data[i].outpower;
    }

    // 均值
    double sum_g = 0, sum_p = 0;
    for (int i = 0; i < n; ++i)
    {
        sum_g += data[i].gain;
        sum_p += data[i].outpower;
    }
    st.gain_mean = sum_g / n;
    st.power_mean = sum_p / n;

    // 标准差
    double sum_g2 = 0, sum_p2 = 0;
    for (int i = 0; i < n; ++i)
    {
        double dg = data[i].gain - st.gain_mean;
        sum_g2 += dg * dg;

        double dp = data[i].outpower - st.power_mean;
        sum_p2 += dp * dp;
    }

    // 增益：标准差
    st.gain_std = sqrt(sum_g2 / n);
    // 功率：标准差
    st.power_std = sqrt(sum_p2 / n);

    // ===================== 你要的 离散度（变异系数） =====================
    // 离散度 = 标准差 / 平均值
    st.gain_discrete = st.gain_std / st.gain_mean;
    st.power_discrete = st.power_std / st.power_mean;

    return st;
}


double tiaobian_score(const vector<SweepData>& junyun, const vector<SweepData>& tiaobian)
{
    int size = junyun.size();
    SweepStat junyun_stat = calcSweepStat(junyun);
    SweepStat tiaobian_stat = calcSweepStat(tiaobian);

    // ==================== 功率相对偏差 ====================
    double cha_power_max = (tiaobian_stat.power_max - junyun_stat.power_max) / junyun_stat.power_max;
    double cha_power_mean = (tiaobian_stat.power_mean - junyun_stat.power_mean) / junyun_stat.power_mean;
    double cha_power_std = (tiaobian_stat.power_std - junyun_stat.power_std) / junyun_stat.power_std;
    double cha_power_discrete = (tiaobian_stat.power_discrete - junyun_stat.power_discrete) / junyun_stat.power_discrete;

    // ==================== 增益相对偏差 ====================
    double cha_gain_std = (tiaobian_stat.gain_std - junyun_stat.gain_std) / junyun_stat.gain_std;
    double cha_gain_discrete = (tiaobian_stat.gain_discrete - junyun_stat.gain_discrete) / junyun_stat.gain_discrete;

    // 综合评分（离散度越小越好，所以用减法）
    double score =
        1 * cha_power_max
        + 1 * cha_power_mean
        - 0.01 * cha_power_std        // 功率标准差
        - 0.01 * cha_power_discrete   // 功率离散度
        - 0.01 * cha_gain_std         // 增益标准差
        - 0.01 * cha_gain_discrete;   // 增益离散度

    return score;
}

vector<SweepData> N_tiaobian(LXjiegou jiegou, double cut_percent, vector<double> guanzi_speed, L_YOUHUA LL
, vector<int> indexes,double get_point,double xiuzheng,double TuPian_numble
)
{
	double old_L = jiegou.L;
    double point_numble = guanzi_speed.size();
    vector<SpeedPoint>need_speed = Speed_need(guanzi_speed, cut_percent, get_point);   //提取归一化速度曲线中下降突变的部分，确认需要的点数为10
    
    for (int idx : indexes) {
        jiegou.L = old_L * (need_speed[idx].value - xiuzheng);
        renew_input(jiegou);
        std::cout << "螺距更改为：" << jiegou.L * 1000 << " mm" << std::endl;
        sesan();
        double tiaobian = LL.tubeLength * need_speed[idx].index / point_numble;
        updateDispJson(tiaobian);
    }
    vector<SweepData> tiaobian_data = fre_sweep(sweep_point, bestV, LL);
    plotWithPython(tiaobian_data, TuPian_numble);
    for (int idx : indexes) {
        revertLastDispJson();
    }
    return tiaobian_data;
}

void writeDataToFile(
    const std::string& filename,
    LXjiegou jiegou,
    double L,
    jieduan LL,
    jieduan LL2,
    const std::vector<SweepData>& sweep_data  // 扫频数据（核心改动）
) {
    // 创建输出文件流
    std::ofstream outfile(filename);
    if (!outfile.is_open()) {
        std::cerr << "错误：无法打开文件 " << filename << " 进行写入！" << std::endl;
        return;
    }

    // ===================== 设计参数 =====================
    outfile << "#设计参数:" << std::endl;
    outfile << "工作电压:" << V << "V" << std::endl;
    outfile << "工作频段:" << minfre << "GHz - " << maxfre << "GHz" << std::endl;
    outfile << "增益:" << Gain << "db" << std::endl;
    outfile << "输出功率:" << Pout << "W" << std::endl;
    outfile << std::endl;

    // ===================== 色散结构参数 =====================
    outfile << "# 色散结构参数:" << std::endl;
    outfile << "螺旋线内半径=" << jiegou.Ra * 1000 << " mm" << std::endl;
    outfile << "螺旋线外半径=" << jiegou.Rb * 1000 << " mm" << std::endl;
    outfile << "螺距=" << jiegou.L * 1000 << " mm" << std::endl;
    outfile << "屏蔽壳内径=" << jiegou.Rc * 1000 << " mm" << std::endl;
    outfile << "翼片内半径=" << jiegou.Rg * 1000 << " mm" << std::endl;
    outfile << "螺旋线宽度=" << jiegou.del * 1000 << " mm" << std::endl;
    outfile << "翼片角度=" << jiegou.fir << std::endl;
    outfile << std::endl;

    // ===================== 管长与衰减 =====================
    outfile << "最终管长:" << L << "mm" << std::endl;
    outfile << "一段衰减:" << LL.A << "mm--" << LL.B << "mm" << std::endl;
    outfile << "二段衰减:" << LL.C << "mm--" << LL.D << "mm" << std::endl;
    outfile << "三段衰减:" << LL2.A << "mm--" << LL2.B << "mm" << std::endl;
    outfile << "四段衰减:" << LL2.C << "mm--" << LL2.D << "mm" << std::endl;
    outfile << "截断:" << LL.B << "mm--" << LL.C << "mm" << std::endl;
    outfile << "第二个截断:" << LL2.B << "mm--" << LL2.C << "mm" << std::endl;
    outfile << std::endl;

    // ===================== 遍历所有扫频点并写入 =====================
    outfile << "# 频率(GHz)\t增益(dB)\t输出功率(W)" << endl;
    outfile << fixed << setprecision(6);

    // ================= 遍历写入所有扫频点=================
    for (const auto& data : sweep_data) {
        outfile << data.fre << "\t"    // 频率
            << data.gain << "\t"    // 增益
            << data.outpower << "\n";   // 输出功率
    }

    // 关闭文件
    outfile.close();
    std::cout << " 所有扫频数据已成功写入文件: " << filename << std::endl;
}

void saveJumpPointsToTxt(
    const vector<int>& bestIndexes,    
    const vector<SpeedPoint>& need_speed_1,
    int totalPoint,
    double tubeLen,
    double pitchL,
    const string& filename_1)
{
    ofstream fout(filename_1);
    fout << fixed << setprecision(4);

    fout << "跳变点索引\t管长位置(mm)\t螺距值(mm)\n";

    for (int idx : bestIndexes)
    {
     
        double speed = need_speed_1[idx].value;
        double pos = need_speed_1[idx].index * tubeLen / totalPoint;   // 管长位置
        double pitch = speed * m_mm(pitchL);                     // 螺距

        fout << idx << "\t\t"
            << pos << "\t\t"
            << pitch << "\n";
    }
    fout.close();
}