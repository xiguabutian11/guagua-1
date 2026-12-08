#include "dispDtProcess.h"
#include <algorithm>

map<double, map<double, dispDataOfFreq, DoubleComparator>, DoubleComparator> dispDtPro::dispDatas;
vector<double> dispDtPro::centerFreqVpInfo;
unordered_map<string, unordered_map<string, boost::math::interpolators::barycentric_rational<double>>> dispDtPro::dispFuncs;
std::shared_mutex dispDtPro::dispDataMtx;
set<double> dispDtPro::positions;


map<double, map<double, dispDataOfFreq, DoubleComparator>, DoubleComparator> dispDtPro::getDispData()
{
	std::shared_lock<std::shared_mutex> lock(dispDataMtx);
	return dispDatas;
}

void dispDtPro::dispFuncsGeneration()
{
	const usrData& data = usrData::getInstance();
	dispFuncs.clear();
	for (auto& disp : data.curCalGroup.disp.dispInfo) {
		string name = disp.first;
		unordered_map<string, boost::math::interpolators::barycentric_rational<double>> funcsTemp;

		vector<vector<double>> kcArray = mapToVector(disp.second.kc);
		boost::math::interpolators::barycentric_rational<double> kcFunc(kcArray[0].begin(),kcArray[0].end(),kcArray[1].begin(),kcArray[0].size()-1);
		funcsTemp.insert_or_assign(dispFuncType["kc"], kcFunc);

		vector<vector<double>> vpArray = mapToVector(disp.second.vp);
		boost::math::interpolators::barycentric_rational<double> vpFunc(vpArray[0].begin(), vpArray[0].end(), vpArray[1].begin(),vpArray[0].size()-1);
		funcsTemp.insert_or_assign(dispFuncType["vp"], vpFunc);

		vector<vector<double>> alArray = mapToVector(disp.second.al);
		boost::math::interpolators::barycentric_rational<double> alFunc(alArray[0].begin(),alArray[0].end(),alArray[1].begin(),alArray[0].size()-1);
		funcsTemp.insert_or_assign(dispFuncType["al"], alFunc);

		dispFuncs[name]=funcsTemp;
	}
}

void dispDtPro::dispDatasGeneration(const vector<double>& freqs)
{
	const usrData& data = usrData::getInstance();
	set<double> freqsArray(freqs.begin(), freqs.end());
	double centerFreq = data.curCalGroup.calS.centerFreq.freq;
	if (centerFreq == 0) {
		double sum = 0;
		for (auto& freq : freqsArray) {
			sum += freq;
		}
		centerFreq = sum / static_cast<int>(freqsArray.size());
	}

	dispDatas.clear();
	centerFreqVpInfo.clear();
	positions.clear();

	for (auto& freq : freqsArray) {
		map<double, dispDataOfFreq, DoubleComparator> mapTemp;
		for (auto& pos : data.curCalGroup.disp.samplePoints) {
			dispDataOfFreq dispTemp;

			double position = pos.first;
			string name = pos.second.dispKey;
			const auto& vpFunc = dispFuncs[name].find(dispFuncType["vp"]);
			dispTemp.vp = vpFunc->second(freq);
			const auto& kcFunc = dispFuncs[name].find(dispFuncType["kc"]);
			dispTemp.kc = kcFunc->second(freq);
			const auto& alFunc = dispFuncs[name].find(dispFuncType["al"]);
			dispTemp.al = alFunc->second(freq);

			mapTemp.insert_or_assign(position, dispTemp);
		}
		dispDatas.insert_or_assign(freq, mapTemp);
	}
	vector<double> samPoints;
	for (auto& pos : data.curCalGroup.disp.samplePoints) {
		double vp;
		double position = pos.first;
		string name = pos.second.dispKey;
		const auto& vpFunc = dispFuncs[name].find(dispFuncType["vp"]);
		vp = vpFunc->second(centerFreq);
		vp = vp <= 0 ? 0.1 : vp;

		centerFreqVpInfo.push_back(vp);
		samPoints.push_back(position);
	}
	setDisperPsoToUsrData(samPoints);
	dispDatasSupplement(freqs,samPoints);
	dispDataModify();
}

void dispDtPro::setDisperPsoToUsrData(const vector<double>& samPoints)
{
	int maxNum = ctlData::getInstance().dftValue.maxDispSegs;
	InteractionParams intpar = usrData::getInstance().curCalGroup.intpar;
	intpar.data_swsbeg.clear();

	int S = (int)samPoints.size();
	int N = S - 1;

	// IbN = S + sum(segNums) - K,  where K = count of non-zero segNums.
	// Worst case K = 1 -> IbN = S + maxNum - 1.
	// Cap maxNum so that IbN can never exceed 50 (TAU hard limit).
	int safeMax = 50 - S + 1;
	if (maxNum > safeMax) {
		maxNum = safeMax;
	}

	// Step 1: compute vp difference for each adjacent pair of sample points
	vector<int> segNums(N, 0);
	vector<double> diffes(N, 0);
	double sumDifference = 0;
	for (int i = 0; i < N; ++i) {
		double diffe = std::abs(centerFreqVpInfo[i + 1] - centerFreqVpInfo[i]);
		diffes[i] = diffe;
		sumDifference += diffe;
	}

	// Step 2: floor-allocation + largest-remainder redistribution
	if (sumDifference < 1e-15) {
		// All vp values identical — leave segNums as all zeros
	}
	else {
		int allocated = 0;
		vector<double> remainders(N, 0);
		for (int i = 0; i < N; ++i) {
			double exact = diffes[i] * maxNum / sumDifference;
			int floored = (int)exact;
			segNums[i] = floored;
			remainders[i] = exact - floored;
			allocated += floored;
		}

		// Distribute remaining segments to intervals with largest fractional parts
		int remaining = maxNum - allocated;
		vector<int> indices(N);
		for (int i = 0; i < N; ++i) indices[i] = i;
		std::sort(indices.begin(), indices.end(),
			[&](int a, int b) { return remainders[a] > remainders[b]; });
		for (int k = 0; k < remaining && k < N; ++k) {
			segNums[indices[k]]++;
		}
	}

	// Step 3: generate axial positions from segment counts
	for (int i = 0; i < N; ++i) {
		vector<double> poses = funcsTwo::fixedNumEvenSeg(
			samPoints[i], samPoints[i + 1], segNums[i]);
		for (auto& it : poses) {
			positions.insert(it);
		}
	}
	for (auto& it : positions) {
		intpar.data_swsbeg.push_back(it);
	}
	usrData::getInstance().setDataIntpar(intpar);
}


void dispDtPro::dispDatasSupplement(const vector<double>& freqs, const vector<double>& samPoints)
{
	
	set<double> freqsArray(freqs.begin(), freqs.end());
	for (auto& freq : freqs) {
		posOrientedInterpo(freq, samPoints);
	}
}

void dispDtPro::dispDataModify()
{
	auto& data = ctlData::getInstance().dftValue;
	for (auto& freq : dispDatas) {
		for (auto& disp : freq.second) {
			disp.second.kc = disp.second.kc > 0 ? disp.second.kc : data.defaultKc;
			disp.second.vp = disp.second.vp > 0 ? disp.second.vp : data.defaultVp;
			disp.second.al = disp.second.al > 0 ? disp.second.al : data.defaultAl;
		}
	}
}


inline void dispDtPro::posOrientedInterpo(const double& freq, const vector<double>& samPoints)
{
	const dispDataInfo& data = usrData::getInstance().curCalGroup.disp;
	vector<double> kc;
	vector<double> vp;
	vector<double> al;
	for (auto& it : dispDatas[freq]) {
		kc.push_back(it.second.kc);
		vp.push_back(it.second.vp);
		al.push_back(it.second.al);
	}

	boost::math::interpolators::barycentric_rational<double> kcInterpo(samPoints.begin(), samPoints.end(), kc.begin(),1);
	boost::math::interpolators::barycentric_rational<double> vpInterpo(samPoints.begin(), samPoints.end(), vp.begin(), 1);
	boost::math::interpolators::barycentric_rational<double> alInterpo(samPoints.begin(), samPoints.end(), al.begin(), 1);
	for (auto& point : positions) {
		if (data.samplePoints.count(point)) {
			continue;
		}
		dispDataOfFreq dispTemp;
		dispTemp.kc = kcInterpo(point);
		dispTemp.vp = vpInterpo(point);
		dispTemp.al = alInterpo(point);

		dispDatas[freq].insert_or_assign(point, dispTemp);
	}
}

inline vector<vector<double>> dispDtPro::mapToVector(const map<double, double, DoubleComparator>& maps)
{
	vector<double> freq;
	vector<double> obj;
	for (auto& it : maps) {
		freq.push_back(it.first);
		obj.push_back(it.second);
	}
	return { freq,obj };
}
