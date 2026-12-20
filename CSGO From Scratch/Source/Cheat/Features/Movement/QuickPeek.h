#pragma once

#include <Volvo/Classes/Vector.h>

class CUserCmd;

// Quick peek assist: pressing the key marks where you stand. Peek out; once you have shot (or,
// optionally, once you let go of the movement keys) it walks you back to the mark at full speed and
// brakes on it. Letting go of the key forgets the mark.
//
// With no key (always on) the mark follows you whenever you stand still, and only a shot brings
// you back.
class QuickPeek
{
public:
	// before engine prediction (it sets this command's movement)
	void OnCreateMove(CUserCmd* Cmd);

	// after the aimbots / trigger bot: did this command fire?
	void AfterAim(CUserCmd* Cmd);

	void OnPaintTraverse();
	void Reset();

	// the aimbots' auto stop must not hold us in place while we walk back
	bool BlocksAutoStop() const { return Returning && !Braking; }

private:
	bool HasSpot = false;
	bool Returning = false;
	bool Braking = false;
	Vector Spot{};
};

QuickPeek* GetQuickPeek();
