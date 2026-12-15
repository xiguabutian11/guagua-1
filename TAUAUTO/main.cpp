#include"NEW/TIAOBIAN_youhua.h"
#include <filesystem>
#include <fstream>
namespace fs = std::filesystem;

void clearTempFolder() {
	string temp_path = TAUAUTO_PATH+"/temp";
	std::error_code ec;
	if (fs::exists(temp_path)) {
		fs::remove_all(temp_path, ec);
	}
	fs::create_directory(temp_path, ec);
}

int runSimulation(const SimulationParams& params){

	applySimulationParams(params);
	
	guanzi_type = 1;
	if (Gain > 20 && Gain < 45) { guanzi_type = 2; }
	else if (Gain>=45&&Gain < 70) {
		guanzi_type = 3;
	}
	else if (Gain>=70)
	{
		std::cerr << "错误：增益过大（>=70dB），程序终止！" << std::endl;
		exit(EXIT_FAILURE);
	}
	simProgress.tubeType = guanzi_type;
	simProgress.running = true;
	simProgress.stage = 1;  // Stage 1: 参数初始化完成
	
	clearTempFolder();
	if (V < 2500) {
		std::cout << "电压过低，电压设为2500" << std::endl;
		V = 2500;
	};

	//---------------单段管子初始化----------------
	datachange::lossDataChange(0, 0, 0, 0, 0);
	//=============================================
    BEST liu;
	jieduan L_L = { 0,0,0,0 };
	jieduan L_L_2 = { 0,0,0,0 };
	LXjiegou jiegou = YOUHUA_sesan(minfre, maxfre, V, Pout, 0);
	

	simProgress.stage = 2;  // Stage 2: 单周期色散结构已计算

	double step = two_point(jiegou.L * 1000 * 0.3);
	if (step >= 1) { step = 1; }
	datachange::tubeDataChange("interstep", step);
	
	double r = 1000 * jiegou.Ra;                //单位mm 
	datachange::beamDataChange("outerR", 0.5*r);
	datachange::beamDataChange("tunnelR", r);
	convertTxtToJson(outputPath, dispdatapath, minfre, maxfre, L_L,L_L_2);
	double I = DianLiu::way_1(Pout, V, miu);
	datachange::changecalsetting("i", I);
	double fre = minfre  +(maxfre- minfre)*1/2;
	//--------------管长和磁场的初始化---------------
	double length = jiegou.L*1000*20+30;                               //30mm缓冲量对于60ghz高频管偏长了！！！！！！！！！！！！！！！！
	if (maxfre > 50) {
		length = jiegou.L * 1000 * 20 ;                               //30mm缓冲量对于60ghz高频管偏长了！！！！！！！！！！！！！！！！
	}
	datachange::tubeDataChange("tubeLength", length);
	simProgress.tubeLength = length;
	double mag_A = mag1(V, 0.5 * r,I,1.8);
	double mag_period = mag2(V, r/2, I);
	datachange::mag(mag_A, mag_period);
	//--------------磁场优化------------
	while (mag_judge(fre, 0.001*mostpin, V, mag_A, mag_period) == 0) 
	{
		mag_A += 0.01;
		datachange::mag(mag_A, mag_period);
	}
	mag_A = mag1(V, 0.5 * r, I, 1.8);

    //========简单优化电压==========
	double startV=liu.bestvoltage2(V, fre, I, Vjiange);
	double start_voltage = V;
	//-------------优化电压---------------
	LXjiegou old_jiegou = jiegou;
	jiegou=voltage_YOUHUA_Brief(startV, start_voltage, mag_A, mag_period);
	if (jiegou.Ra == 0 && jiegou.Rb == 0 && jiegou.L == 0 &&
		jiegou.Rc == 0 && jiegou.Rg == 0 && jiegou.del == 0 &&
		jiegou.fir == 0) {
		jiegou = old_jiegou;
	}
	
	simProgress.stage = 3;  // Stage 3: 第一次电压优化完成
	//--------------根据管长找小信号功率---------------
	double small_pin = smallpin(length);             
	//--------------寻找最佳电压---------------
	bestV = liu.bestvoltage2(V, fre, I, Vjiange);              //实际最佳电压变量
	simProgress.bestV = bestV;
	double test_voltage = start_voltage;                              //设计目标时涉及的电压
	V_change = V_change / 2;
	//--------------优化电压---------------
	old_jiegou = jiegou;
	jiegou=voltage_YOUHUA(bestV, length, mag_A, mag_period);
	if (jiegou.Ra == 0 && jiegou.Rb == 0 && jiegou.L == 0 &&
		jiegou.Rc == 0 && jiegou.Rg == 0 && jiegou.del == 0 &&
		jiegou.fir == 0) {
		jiegou = old_jiegou;
	}
	
	simProgress.stage = 4;  // Stage 4: 第二次电压优化完成，最佳电压已确定
	//--------------寻找截断对应的管长位置---------------
	double L_cut=0;
	double L_cut_2=0;
	if (guanzi_type ==2) {
		L_cut = two_point(L_from_smallGain(Gain*0.45, jiegou.L));
		std::cout << "双段管子截断位置：" << L_cut << "mm" << std::endl;
		if (L_cut < 20)
		{
			L_L.A = two_point(L_cut * 0.6);
			L_L.B = two_point(L_cut * 0.9);
			L_L.C = two_point(L_cut * 1.1);
			L_L.D = two_point(L_cut * 1.4);
		}
		else {
			L_L.A = L_cut - 8;
			L_L.B = L_cut - 2;
			L_L.C = L_cut + 2;
			L_L.D = L_cut + 8;
		}
		//---------------增加截断与衰减----------------
		datachange::lossDataChange(1, L_L.A, L_L.B, L_L.C, L_L.D);
		convertTxtToJson(outputPath, dispdatapath, minfre , maxfre , L_L, L_L_2);
		// Update cut/attenuation progress (type 2)
		simProgress.L_cut1 = L_cut;
		simProgress.att1_A = L_L.A;
		simProgress.att1_B = L_L.B;
		simProgress.att1_C = L_L.C;
		simProgress.att1_D = L_L.D;
	}

	if (guanzi_type == 3) {
		L_cut = two_point(L_from_smallGain(Gain * 0.3, jiegou.L));
		std::cout << "三段管子第一处截断位置：" << L_cut << "mm" << std::endl;
		if (L_cut < 20)
		{
			L_L.A = two_point(L_cut * 0.6);
			L_L.B = two_point(L_cut * 0.9);
			L_L.C = two_point(L_cut * 1.1);
			L_L.D = two_point(L_cut * 1.4);
		}
		else {
			L_L.A = L_cut - 8;
			L_L.B = L_cut - 2;
			L_L.C = L_cut + 2;
			L_L.D = L_cut + 8;
		}
		//---------------增加截断与衰减----------------
		datachange::lossDataChange(1, L_L.A, L_L.B, L_L.C, L_L.D);
		convertTxtToJson(outputPath, dispdatapath, minfre , maxfre , L_L, L_L_2);
		// Update cut1 progress (type 2)
		simProgress.L_cut1 = L_cut;
		simProgress.att1_A = L_L.A;
		simProgress.att1_B = L_L.B;
		simProgress.att1_C = L_L.C;
		simProgress.att1_D = L_L.D;

		L_cut_2 = two_point(L_from_smallGain(Gain * 0.65, jiegou.L));
		std::cout << "三段管子第二处截断位置：" << L_cut_2 << "mm" << std::endl;
		L_L_2.A = L_cut_2 - 8;
		L_L_2.B = L_cut_2 - 2;
		L_L_2.C = L_cut_2 + 2;
		L_L_2.D = L_cut_2 + 8;

		datachange::lossDataChange_2(L_L.A, L_L.B, L_L.C, L_L.D, L_L_2.A, L_L_2.B, L_L_2.C, L_L_2.D);
		convertTxtToJson(outputPath, dispdatapath, minfre , maxfre , L_L, L_L_2);
		// Update cut2 progress (type 3)
		simProgress.L_cut2 = L_cut_2;
		simProgress.att2_A = L_L_2.A;
		simProgress.att2_B = L_L_2.B;
		simProgress.att2_C = L_L_2.C;
		simProgress.att2_D = L_L_2.D;
	}
	simProgress.stage = 5;  // Stage 5: 截断与衰减数据已计算

	//---------------管长和输入功率固定----------------
	datachange::changecalsetting("pin",0.01 );
	double L1 = two_point(pre_length(jiegou.L));
	datachange::tubeDataChange("tubeLength", L1);
	simProgress.tubeLength = L1;
	//================对之后要比较的频点都进行磁场优化================
	while (
		mag_judge(fre, 0.01, bestV, mag_A, mag_period) == 0||
		mag_judge(minfre, 0.01, bestV, mag_A, mag_period) == 0||
		mag_judge(maxfre, 0.01, bestV, mag_A, mag_period) == 0
		)
	{
		mag_A += 0.01;
		datachange::mag(mag_A, mag_period);
	}
	std::cout << "优化后磁场，幅度：" << mag_A << std::endl;
	mag_A = mag1(bestV, 0.5 * r, I, 1.8);
	
	//================对多个频点进行比较================
	double bestfre = liu.bestfre();
	datachange::changecalsetting("frequency", bestfre);
	//==============获得大磁场下的一个偏长管长=================
	L_YOUHUA LL;
	LL = L_from_Gain(Gain, 0.5, L1);
	datachange::tubeDataChange("tubeLength", LL.tubeLength);
	simProgress.tubeLength = LL.tubeLength;
	//--------------三点磁场优化------------
	while (mag_judge(fre, small_pin, bestV, mag_A, mag_period) == 0 ||
		mag_judge(minfre, small_pin, bestV, mag_A, mag_period) == 0 ||
		mag_judge(maxfre, small_pin, bestV, mag_A, mag_period) == 0)
	{
		mag_A += 0.01;
		mag_period = mag2(bestV, r / 2, I);
		datachange::mag(mag_A, mag_period);
	}
	std::cout << "优化后磁场，幅度：" << mag_A << std::endl;
	mag_A = mag1(bestV, 0.5 * r, I, 1.8);
	//===================二轮寻找管长==================
	datachange::changecalsetting("frequency", bestfre);
	if (LL.tubeLength <= 250) {
		LL = L_from_Gain(Gain, 0.5, LL.tubeLength);
		datachange::tubeDataChange("tubeLength", LL.tubeLength);
	}
	
	vector<SweepData> junyun_data = fre_sweep(sweep_point, bestV, LL);   //均匀管子的扫频数据作为参考组
	plotWithPython(junyun_data, 0);

	// 是否跳变由界面「跳变策略」选择（原为 MessageBox 弹窗询问）
	int result = 0;
	if (params.jumpMode <= 0)
	{
		std::cout << "不执行跳变优化，结果已经保留到 gain_data.txt" << std::endl;
		writeDataToFile("gain_data.txt", jiegou, LL.tubeLength, L_L, L_L_2, junyun_data);
		return 0;   // 不能用 exit()，否则会终止宿主 Qt 进程
	}
	std::cout << "无跳变扫频数据已保存在序列为 0，继续执行跳变优化" << std::endl;
	//-----------------获取电子速度为跳变做准备-----------------
	SaturationResult NN_1 = best_pin1(fre, bestV, LL.optimalPin, LL.tubeLength);
	vector<double>guanzi_speed = Get_speed(fre,NN_1.optimalPin,bestV); //中心频点的归一化速度曲线
	double speed_point = guanzi_speed.size();
	double cut_percent =0;
	if(L_cut !=0)
	{
		cut_percent = L_cut / LL.tubeLength;
		if (L_cut_2 != 0) 
		{
			cut_percent = L_cut_2 / LL.tubeLength;
		}
	}
	vector<double> score_array;
	
	//======================== 跳变方案 ===========================
	// 界面「跳变设置」页给出每组跳变点位置；图片序列号按顺序自动生成 1,2,3...
	vector<pair<vector<int>, double>> task_list;
	if (!params.jumpTasks.empty()) {
		for (size_t i = 0; i < params.jumpTasks.size(); ++i)
			task_list.push_back({ params.jumpTasks[i], double(i + 1) });
	} else {
		// 界面未配置时回退到原默认方案（独立运行/旧调用兼容）
		task_list = {
			{{10}, 1},
			{{2,8,15,19}, 2},
			{{2,4,8,11,15,17,19}, 3}
		};
	}

	// 方案映射输出：tiaobian_try/jump_schemes.txt，供界面「输出功率扫频」页把
	// sweep_data_N 对应到跳变方案。每行：序列号|best 或 scheme|跳变点（逗号分隔）
	auto writeSchemeMap = [&](int bestSeq) {
		std::ofstream mf("tiaobian_try/jump_schemes.txt", std::ios::trunc);
		if (!mf) return;
		for (size_t i = 0; i < task_list.size(); ++i) {
			const int seq = int(i + 1);
			const vector<int>& pts = task_list[i].first;
			mf << seq << "|" << (seq == bestSeq ? "best" : "scheme") << "|";
			for (size_t k = 0; k < pts.size(); ++k) {
				if (k) mf << ",";
				mf << pts[k];
			}
			mf << "\n";
		}
	};
	writeSchemeMap(0);
	vector<SweepData> tiaobian_1;
	vector<SweepData> best_data;   // 最高分方案的曲线数据（循环中留存，不再重算/重画）
	int bestSeq = 0;
	double bestScore = 0;
	for (auto& task : task_list) {
		tiaobian_1 = N_tiaobian(jiegou, cut_percent, guanzi_speed, LL, task.first, 20, 0, task.second);
		double score = tiaobian_score(junyun_data, tiaobian_1);
		score_array.push_back(score);
		if (bestSeq == 0 || score > bestScore) {
			bestScore = score;
			bestSeq = int(task.second);
			best_data = tiaobian_1;
		}
	}

	// ---- 单跳变：选取得分最高的方案，落盘最终结果（不重新生成图）----
	// 各方案的 sweep_data_N / sweep_plot_N 已在上面循环生成；不再调用 N_tiaobian 重算覆盖
	if (bestSeq > 0)
	{
		std::cout << "最高得分序列号：" << bestSeq << std::endl;
		vector<SpeedPoint> need_speed_1 = Speed_need(guanzi_speed, cut_percent, 20);
		saveJumpPointsToTxt(
			task_list[(size_t)(bestSeq - 1)].first,
			need_speed_1,
			speed_point,
			LL.tubeLength,
			jiegou.L,
			"jump_point.txt"
		);
		std::cout << "计算结束,结果已经保留到 gain_data.txt" << std::endl;
		writeDataToFile("gain_data.txt", jiegou, LL.tubeLength, L_L, L_L_2, best_data);
		writeSchemeMap(bestSeq);   // 标注最优方案，供界面选择框下方显示
	}
	// 多跳变流程尚未启用
	return 0;

	int max_seq;
	max_seq = max_element(score_array.begin(), score_array.end()) - score_array.begin() + 1;
	std::cout << "最高得分序列号：" << max_seq << std::endl;

	result = MessageBoxA(
		NULL,
		"单跳变最好得分图已经得出，判断是否执行【多跳变优化】？\n\n是 = 继续\n否 = 不继续",
		"跳变确认",
		MB_YESNO | MB_ICONEXCLAMATION
	);
	vector<SpeedPoint>need_speed_1 = Speed_need(guanzi_speed, cut_percent, 20);
	if (result == IDNO)
	{
		std::cout << "计算结束,结果已经保留到 gain_data.txt" << std::endl;
		vector<SweepData> tiaobian_2 = N_tiaobian(jiegou, cut_percent, guanzi_speed, LL, task_list[max_seq-1].first, 20, 0, 1);
		saveJumpPointsToTxt(
			task_list[(size_t)(max_seq - 1)].first,   
			need_speed_1,
			speed_point,        
			LL.tubeLength,      
			jiegou.L,
			"jump_point.txt"
		);
		std::cout << "扫频数据已经保存在序列图1中" << std::endl;
		writeDataToFile("gain_data.txt", jiegou, LL.tubeLength, L_L, L_L_2, tiaobian_2);
		exit(EXIT_FAILURE);
	}
	score_array.clear();
	task_list = {
	{{2,3,4,5,6,7,8,9,10}, 2}
	};
	for (auto& task : task_list) {
		tiaobian_1 = N_tiaobian(jiegou, cut_percent, guanzi_speed, LL, task.first, 20, 0, task.second);
		double score = tiaobian_score(junyun_data, tiaobian_1);
		score_array.push_back(score);
	}
	max_seq = max_element(score_array.begin(), score_array.end()) - score_array.begin() + 1;
	std::cout << "最高得分序列号：" << max_seq << std::endl;
	
	std::cout << "计算结束,结果已经保留到 gain_data.txt" << std::endl;
	vector<SweepData> tiaobian_2 = N_tiaobian(jiegou, cut_percent, guanzi_speed, LL, task_list[max_seq - 1].first, 20, 0, 1);
	std::cout << "扫频数据已经保存在序列图1中" << std::endl;
	saveJumpPointsToTxt(
		task_list[(size_t)(max_seq - 1)].first,
		need_speed_1,
		speed_point,
		LL.tubeLength,
		jiegou.L,
		"jump_point.txt"
	);
	writeDataToFile("gain_data.txt", jiegou, LL.tubeLength, L_L, L_L_2, tiaobian_2);
	exit(EXIT_FAILURE);



	double point_numble = guanzi_speed.size();
	double old_L = jiegou.L;
	vector<SpeedPoint>need_speed = Speed_need(guanzi_speed, cut_percent, 8);
	//-----------------根据轴向电子速度决定跳变位置，对每个跳变位置处评分-----------------
	for (int i = 0; i < need_speed.size(); i++)
	{
		//==========更新跳变结构==========
		jiegou.L = old_L * (need_speed[i].value-0.005);
		renew_input(jiegou);
		std::cout << "螺距更改为：" << jiegou.L*1000 << " mm" << std::endl;
		sesan();

		double tiaobian = LL.tubeLength*need_speed[i].index / point_numble;
		updateDispJson(tiaobian);

		vector<SweepData> tiaobian_data= fre_sweep(sweep_point, bestV, LL);
		double score = tiaobian_score(junyun_data, tiaobian_data);  //评分系统
		score_array.push_back(score);

		plotWithPython(tiaobian_data, i+1);
		revertLastDispJson();
	}
	//-----------------根据得分结果确定最终跳变位置-----------------
	cout << "\n=============================================" << endl;
	cout << "所有跳变点得分结果：" << endl;
	for (int i = 0; i < score_array.size(); i++)
	{
		cout << "第 " << i << " 个点：\t" << score_array[i] << endl;
	}
	double max_score = score_array[0];
	int max_index = 0;

	for (int i = 1; i < score_array.size(); i++)
	{
		if (score_array[i] > max_score)
		{
			max_score = score_array[i];
			max_index = i;
		}
	}
	cout << "=============================================" << endl;
	cout << "最高得分：\t" << max_score << endl;
	cout << "对应位置：\t第 " << max_index << " 个点" << endl;
	cout << "=============================================" << endl;
	//-----------------在最终跳变位置处微调螺距-----------------
	double old_score = max_score;
	double tiaobian = LL.tubeLength * need_speed[max_index].index / point_numble;
	double cut_step = 0.01 / 1000;
	int dir = 0;

	cout << "\n=============================================" << endl;
	cout << "开始螺距微调优化（步长 = " << cut_step << "）" << endl;
	cout << "=============================================" << endl;

	// 先正向试探
	jiegou.L = old_L * (need_speed[max_index].value - 0.005);
	jiegou.L += cut_step;
	renew_input(jiegou);
	std::cout << "螺距更改为：" << jiegou.L * 1000 << " mm" << std::endl;
	sesan();
	updateDispJson(tiaobian);
	vector<SweepData> data_pos = fre_sweep(sweep_point, bestV, LL);
	plotWithPython(data_pos, need_speed.size() + 1);
	double score_pos = tiaobian_score(junyun_data, data_pos);
	revertLastDispJson();
	cout << "→ 正向试探得分：" << score_pos << "  |  基准得分：" << old_score << endl;

	if (score_pos > old_score)
	{
		cout << "正向更优，确定方向：增大螺距" << endl;
		dir = 1;
	}
	else
	{
		cout << "正向无提升，开始反向试探" << endl;

		jiegou.L -= cut_step;
		jiegou.L -= cut_step;
		renew_input(jiegou);
		std::cout << "螺距更改为：" << jiegou.L * 1000 << " mm" << std::endl;
		sesan();
		updateDispJson(tiaobian);
		vector<SweepData> data_neg = fre_sweep(sweep_point, bestV, LL);
		plotWithPython(data_neg, need_speed.size() + 2);
		double score_neg = tiaobian_score(junyun_data, data_neg);
		revertLastDispJson();
		cout << "→ 反向试探得分：" << score_neg << "  |  基准得分：" << old_score << endl;

		if (score_neg > old_score)
		{
			cout << "反向更优，确定方向：减小螺距" << endl;
			dir = -1;
		}
		else
		{
			cout << "正反方向均无提升，不进行优化，恢复原始长度" << endl;
			jiegou.L += cut_step;
		}
	}

	// 迭代优化
	while (dir != 0)
	{
		cout << "\n→ 沿方向 " << dir << " 继续优化..." << endl;

		jiegou.L += dir * cut_step;
		renew_input(jiegou);
		std::cout << "螺距更改为：" << jiegou.L * 1000 << " mm" << std::endl;
		sesan();
		updateDispJson(tiaobian);
		vector<SweepData> cur_data = fre_sweep(sweep_point, bestV, LL);
		plotWithPython(cur_data, need_speed.size() + 3);
		double cur_score = tiaobian_score(junyun_data, cur_data);
		revertLastDispJson();
		cout << "→ 当前得分：" << cur_score << "  |  历史最优：" << old_score << endl;

		if (cur_score <= old_score)
		{
			cout << "得分不再提升，回退到最优位置并停止优化" << endl;
			jiegou.L -= dir * cut_step;
			break;
		}

		old_score = cur_score;
		cout << "得分提升，继续迭代" << endl;
	}

	cout << "\n=============================================" << endl;
	cout << "螺距优化全部完成，最终长度：" << jiegou.L << endl;
	cout << "开始绘制最终优化结果" << endl;
	cout << "=============================================\n" << endl;

	renew_input(jiegou);
	sesan();
	updateDispJson(tiaobian);
	vector<SweepData> cur_data = fre_sweep(sweep_point, bestV, LL);
	plotWithPython(cur_data, need_speed.size() + 4);
	revertLastDispJson();
	exit(EXIT_FAILURE);
    
	system(("python " + TAUAUTO_PATH + "/plot.py").c_str());
  }

#ifndef GUA_GUA_BUILD
int main() {
    return runSimulation();
}
#endif
 