#pragma once

#include <Volvo/Classes/CUserCmd.h>
#include <Volvo/Classes/CMoveData.h>

class Prediction
{
public:
	void Start(CUserCmd* Cmd);
	void End();

	int GetOldFlags() { return this->OldFlags; };
	bool IsInPrediction() { return this->InPrediction; };

	Vector PredictPositionAtCondition(CUserCmd* Cmd, int Flag = -1, float Speed = -1);
private:
	CUserCmd CmdCpy{};
	CUserCmd* OldCurrentCommand{};
	CMoveData Move{};
	float OldCurrentTime{};
	float OldFrameTime{};

	bool InPrediction{};

	int OldFlags{};
};

Prediction* GetPrediction();