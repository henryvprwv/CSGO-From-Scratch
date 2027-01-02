#pragma once

#include <Volvo/Classes/CUserCmd.h>
#include <Volvo/Classes/CMoveData.h>
#include <vector>

class Prediction
{
public:
	void Start(CUserCmd* Cmd);
	void End();

	void OnCreateMove(CUserCmd* Cmd);

	int GetOldFlags() { return this->OldFlags; };
	bool IsInPrediction() { return this->InPrediction; };
	Vector GetOldAbsOrigin() { return this->OldAbsOrigin; };
	Vector GetOldVelocity() { return this->OldVelocity; };

	Vector GetPredictedLandingPos() { return this->PredictedLandingPos; };
	float GetPredictedFallDamage() { return this->PredictedFallDamage; };

	bool ShouldSupressSounds() { return this->SupressSounds; };

	Vector PredictLandingPosition(CUserCmd* Cmd, float* FallDamage);
private:
	CUserCmd CmdCpy{};
	CUserCmd* OldCurrentCommand{};
	CMoveData Move{};
	float OldCurrentTime{};
	float OldFrameTime{};
	int OldFlags{};
	Vector OldAbsOrigin{};
	Vector OldVelocity{};

	Vector PredictedLandingPos{};
	float PredictedFallDamage{};

	bool InPrediction{};
	bool SupressSounds{};
};

Prediction* GetPrediction();