#pragma once

#include <string>

// one sticker on a weapon (EStickerAttributeType: id, wear, scale, rotation)
struct StickerSlot
{
	int Kit = 0;                // sticker kit id, 0 = empty
	float Wear = 0.f;           // 0 = new .. 1 = scraped off
	float Scale = 1.f;
	float Rotation = 0.f;       // degrees
};

constexpr int MaxStickers = 5;  // rifles have 4 slots, a few weapons 5; extra slots are ignored

// one weapon's skin (also used for the knife and the gloves)
struct SkinEntry
{
	int PaintKit = 0;           // 0 = leave the weapon alone
	float Wear = 0.0001f;       // 0 factory new .. 1 battle scarred
	int Seed = 0;
	bool StatTrak = false;
	int StatTrakCount = 0;
	int StatTrakMode = 0;       // 0 = static counter, 1 = +1 for every kill with this weapon
	bool Souvenir = false;
	StickerSlot Stickers[MaxStickers];   // weapons only
};

// When a feature runs: always, while a key is held, toggled by a key, or except while a key is held.
// Features check  S.Enabled && Keybinds::IsActive(S.Bind)  (see Keybinds.h); Keybinds::Update keeps
// Held / Toggled current every frame. A bind with no key counts as always on.
struct KeyBind
{
	enum : int { Always = 0, Hold = 1, Toggle = 2, HoldOff = 3 };

	int Key = 0;             // virtual-key code (mouse buttons too)
	int Mode = Always;

	// runtime, not saved
	bool Held = false;
	bool Toggled = false;
	bool WasDown = false;
};

// Everything the menu can change. Features read from here each tick/frame.
struct Config
{
	enum RageStopMode { RageStopFull, RageStopSlowWalk, RageStopAccuracy };

	// defaults match how each feature behaved before the menu existed
	struct
	{
		struct
		{
			bool Enabled = true;
			KeyBind Bind{ 0x05, KeyBind::Hold };   // VK_XBUTTON1 (mouse 4)
			bool AutoStop = true;     // quick stop before shooting when moving
			bool AutoScope = true;    // scope in first with snipers
		} TriggerBot;

		bool RecoilControl = true;

		// shoots at where an enemy was a few ticks ago (server lag compensation)
		struct
		{
			bool Enabled = false;
			KeyBind Bind;
			float MaxTime = 0.2f;        // how far back at most, seconds
			bool Draw = true;
			float Color[4] = { 1.f, 1.f, 1.f, 0.6f };
		} Backtrack;

		// HvH aimbot: picks the best hitbox point (through walls if allowed), aims silently and shoots
		struct
		{
			bool Enabled = false;
			KeyBind Bind;
			bool Silent = true;           // your screen doesn't move
			bool AutoFire = true;

			// hitboxes to scan
			bool Head = true;
			bool Chest = true;
			bool Stomach = true;
			bool Arms = false;
			bool Legs = true;
			bool Feet = false;

			float HeadScale = 0.7f;       // multipoint: how far out to the capsule edge (0 = centre only)
			float BodyScale = 0.6f;

			bool AutoWall = true;         // shoot through walls when the damage is enough
			int MinDamage = 30;           // visible targets
			int MinDamageWall = 20;       // through walls
			bool LethalOverride = true;   // take any shot that kills
			bool PreferBody = false;      // a lethal body shot beats a head shot

			int HitChance = 60;           // percent of the spread cone that must hit the target
			int HitChanceSamples = 128;
			bool HitChanceDamage = true;  // a spread ray only counts if it gets through walls with min damage
			bool ShotLog = true;          // log every ragebot shot: hit, or why it missed
			bool ConsoleOnlyLogs = false; // the game console shows only our [KING] lines (con_filter)
			bool ShowPoints = false;      // draw the points the ragebot scans
			bool ShowAim = true;          // mark where the ragebot is aiming
			float ScopeAhead = 0.2f;      // auto scope: also scan from where the eye will be this many seconds ahead
			float PointColor[4] = { 0.35f, 0.7f, 1.f, 1.f };

			bool AutoStop = true;         // stop moving when the hit chance is too low
			int AutoStopMode = RageStopAccuracy;
			int SlowWalkSpeed = 15;       // percent of weapon movement speed
			bool AirAutoStop = false;
			bool AutoScope = true;
			int Target = 0;               // 0 closest to crosshair, 1 most damage, 2 lowest health
		} Rage;
	} Aim;

	// HvH: points the angles the server gets somewhere else than your view (real angles only, no desync)
	struct
	{
		bool Enabled = false;
		KeyBind Bind;
		int Pitch = 1;                // 0 off, 1 down, 2 up, 3 zero, 4 jitter
		int YawBase = 1;              // 0 view angles, 1 at targets
		int Yaw = 1;                  // 0 off, 1 backward, 2 spin, 3 jitter, 4 sideways
		float YawOffset = 0.f;        // degrees added to the yaw
		float JitterRange = 40.f;     // total yaw spread in degrees
		int JitterPattern = 0;        // 0 two-way, 1 three-way, 2 random
		int JitterInterval = 1;       // command ticks per angle
		float SpinSpeed = 30.f;       // degrees per tick
		// these keys face left / right / back (press again to turn off)
		int ManualLeft = 0x25;        // VK_LEFT
		int ManualRight = 0x27;       // VK_RIGHT
		int ManualBack = 0x28;        // VK_DOWN
	} AntiAim;

	// HvH: holds commands back in CL_Move and sends them together
	struct
	{
		bool Enabled = false;
		KeyBind Bind;
		int Mode = 0;                 // 0 static, 1 adaptive, 2 random
		int Choke = 7;                // max commands held back (1-14)
		int Trigger = 0;              // 0 always, 1 standing, 2 moving, 3 in the air
		bool SendOnAttack = true;     // flush held commands on shoot / scope / use
	} FakeLag;

	// HvH: chokes 14 commands, stands up for the first half and ducks for the second. The server only
	// shows others the crouched end of each burst, while the shots in the middle come from standing height.
	struct
	{
		bool Enabled = false;
		KeyBind Bind{ 'C', KeyBind::Hold };
		bool FixView = true;          // keep your camera at standing height instead of bobbing
		bool ShootAtTop = true;       // hold shots back to the command that ends at standing height
	} FakeDuck;

	// Hold the key where you want to peek from, then go: after a shot (or when you let go of the
	// movement keys) it walks you back to that spot.
	struct
	{
		bool Enabled = false;
		KeyBind Bind{ 0x06, KeyBind::Hold };   // VK_XBUTTON2 (mouse 5). Always on: the spot is where you last stood still
		bool ReturnOnRelease = false; // also go back when no movement key is held
		bool Draw = true;
		float Color[4] = { 0.04f, 0.52f, 1.f, 0.9f };
	} QuickPeek;

	struct
	{
		bool Enabled = false;
		KeyBind Bind{ 'V', KeyBind::Toggle, false, true };   // starts toggled on, V switches it
		float Distance = 150.f;
	} Thirdperson;

	struct
	{
		bool BunnyHop = true;
		bool EdgeJump = true;
		bool FastLadder = true;
		bool LadderBounce = true;
		bool QuickStop = true;
		bool InfiniteDuck = false;     // no duck-spam slowdown (keeps IN_BULLRUSH set, see CCSGameMovement::CheckParameters)

		int AutoStrafe = 0;            // 0 off, 1 view angles (follows the mouse), 2 directional (WASD)
		bool StrafeStopOnShift = true; // holding Shift (walk) pauses it

		KeyBind BunnyHopBind;
		KeyBind EdgeJumpBind;
		KeyBind FastLadderBind;
		KeyBind LadderBounceBind;
		KeyBind QuickStopBind;
		KeyBind InfiniteDuckBind;
		KeyBind AutoStrafeBind;
	} Movement;

	struct
	{
		bool Enabled = false;
		KeyBind Bind;
		bool Night = true;             // darken the world
		float NightAmount = 0.75f;     // 0 = off, 1 = nearly black
		bool Tint = false;             // colour the world
		float TintColor[4] = { 0.6f, 0.7f, 1.f, 1.f };
		bool Sky = false;              // colour the sky
		float SkyColor[4] = { 0.05f, 0.05f, 0.12f, 1.f };
		bool TintReplacementSkybox = false;
		std::string SkyboxName;         // empty uses the map's skybox
		bool Props = true;             // darken props (crates, barrels, ...) like the world
		float PropAlpha = 1.f;         // 1 = solid
		float WallAlpha = 1.f;         // 1 = solid; below that you see through walls
	} World;

	struct
	{
		bool Enabled = false;
		KeyBind Bind;
		int Type = 0;                // 0 particle rain, 1 particle snow, 2 thunderstorm
		float Density = 1.f;         // particle control point 3, 0.25..3 (25..300%)
		int LightningFrequency = 4;
		bool LightningOnKill = false; // can run with Weather disabled
		float Volume = 0.6f;
	} Weather;

	struct
	{
		bool Enabled = true;
		KeyBind Bind;
		bool Teammates = false;   // also draw your own team
		bool Box = true;
		bool HealthBar = true;
		bool Snaplines = true;
		bool WeaponIcon = true;       // the kill feed icon of the gun they hold, under the box
		bool BombCarrier = true;      // a C4 icon next to whoever has the bomb

		float BoxColor[4] = { 1.f, 1.f, 1.f, 1.f };
		float SnaplineColor[4] = { 1.f, 1.f, 1.f, 1.f };
		float WeaponIconColor[4] = { 1.f, 1.f, 1.f, 0.9f };

		// planted / dropped bomb, separate from the player ESP
		struct
		{
			bool Enabled = true;
			KeyBind Bind;
			bool Timer = true;        // bar at the top of the screen: time left, defuse, your damage
			bool Damage = true;       // how much the explosion would do to you
			float Color[4] = { 1.f, 0.85f, 0.3f, 1.f };
		} Bomb;

		struct
		{
			bool Enabled = false;
			KeyBind Bind;
			int Range = 1000;
			int LabelLimit = 12;
			float Color[4] = { 1.f, 1.f, 1.f, 1.f };
		} DroppedGear;
	} ESP;

	struct
	{
		bool Enabled = false;
		KeyBind Bind;
		float Fov = 90.f;             // horizontal field of view, degrees
		bool IgnoreScoped = true;     // leave the sniper zoom FOV alone while scoped
		bool OverrideZoom = false;    // own zoom for scoped weapons (works with the FOV changer off too)
		float ZoomScale1 = 0.45f;     // first zoom: this much of your FOV (the AWP's own is 40 / 90)
		float ZoomScale2 = 0.15f;     // second zoom (AWP 10 / 90, scout / autos 15 / 90)
	} FovChanger;

	struct
	{
		bool Enabled = false;
		KeyBind Bind;
		bool Teammates = false;
		int Style = 0;                // 0 outline, 1 rim, 2 edge, 3 edge pulse (GLOWRENDERSTYLE_*)
		bool OnlyBehindWalls = false;
		float Color[4] = { 1.f, 0.25f, 0.25f, 0.8f };
		float TeamColor[4] = { 0.25f, 0.6f, 1.f, 0.8f };
	} Glow;

	// one material pass drawn over a player model
	struct ChamsLayer
	{
		bool Enabled;
		int Material;                 // index into ChamsMaterials (Features/Visuals/Chams.h)
		float Color[4];
		bool Wireframe;
	};

	struct
	{
		bool Enabled = false;
		KeyBind Bind;
		bool Teammates = false;

		ChamsLayer Hidden{ true, 0, { 1.f, 0.2f, 0.2f, 1.f }, false };     // drawn through walls
		ChamsLayer Visible{ true, 1, { 0.2f, 1.f, 0.4f, 1.f }, false };    // off = normal model
		ChamsLayer Overlay{ false, 5, { 1.f, 1.f, 1.f, 1.f }, false };     // drawn on top of the visible pass
	} Chams;

	struct
	{
		bool KillHealthShotEffect = true;
		bool Sounds = false;
		bool WorldHitMarker = false;
		bool ScreenHitMarker = false;
		bool HitSound = true;
		bool KillSound = true;
		int HitSoundChoice = 0;
		int KillSoundChoice = 1;

		// holds use on the planted bomb for you when you are close enough; aims at it in the command only
		bool AutoDefuse = false;
		KeyBind AutoDefuseBind;
		bool DefuseOnlyInTime = true;   // only start when the defuse can finish before it goes off
		bool BulletTracers = false;
		KeyBind BulletTracersBind;
		bool TracerHitsOnly = false;
		float TracerColor[4] = { 1.f, 1.f, 1.f, 1.f };

		bool AutoBuy = false;
		int BuyPrimary = 0;     // 0 none, 1 AWP, 2 SSG 08, 3 auto sniper, 4 AK-47 / M4, 5 SG 553 / AUG
		int BuySecondary = 0;   // 0 none, 1 Deagle, 2 Dual Berettas, 3 P250, 4 Tec-9 / Five-SeveN
		bool BuyArmor = true;   // kevlar + helmet (kevlar alone if that is all you can afford)
		bool BuyDefuser = false;
		bool BuyTaser = false;
		bool BuyHE = false;
		bool BuyMolotov = false;
		bool BuySmoke = false;
		bool BuyFlash = false;
	} Misc;

	struct
	{
		bool Flash = false;
		bool Smoke = false;           // particles and the grey screen when standing in it
		bool Scope = false;           // black scope overlay and its blur
		bool ScopeLines = true;       // thin crosshair lines instead, while scoped with a sniper
		float ScopeLineColor[4] = { 0.f, 0.f, 0.f, 1.f };
		bool VisualRecoil = false;    // view kick / punch (shots still go where they go)

		KeyBind FlashBind;
		KeyBind SmokeBind;
		KeyBind ScopeBind;
		KeyBind VisualRecoilBind;
	} Removals;

	struct
	{
		bool Enabled = false;
		bool AllFinishes = false;     // every skin for every weapon, not just the ones the weapon has
		bool AutoUpdate = true;       // ask the server for a full update when something changes
		SkinEntry Weapons[64];        // indexed like the weapon table in SkinChanger.cpp
		int Knife = 0;                // 0 = keep the knife you have, else index into the knife table
		SkinEntry KnifeSkin;
		int GloveModel = 0;           // 0 = off
		SkinEntry GloveSkin;
		int AgentT = 0;               // 0 = keep, else a hash of the agent's model name (see SkinChanger)
		int AgentCT = 0;
	} Skins;

	struct
	{
		bool Enabled = true;
		KeyBind Bind;
		bool KeepAfterThrow = true;   // keep the path on screen while the nade flies
		bool OnlyPinPulled = true;    // draw the path only once the pin is pulled (off: whenever a nade is out)
		bool EnemyNades = false;      // draw where enemies' nades in the air will go
		float EnemyColor[4] = { 1.f, 0.35f, 0.35f, 1.f };
		float TrailDelay = 0.5f;      // seconds the eraser stays behind the nade
		bool ShowBounces = true;

		float PathColor[4] = { 1.f, 1.f, 1.f, 1.f };
		float BounceColor[4] = { 1.f, 0.78f, 0.f, 1.f };
		float DetonateColor[4] = { 1.f, 0.2f, 0.2f, 1.f };

		// cancels the sideways push your strafing gives the nade (silent yaw change on the throw tick)
		bool StraightThrow = false;
		KeyBind StraightThrowBind;

		// lets go of the nade for you while you hold it, as soon as the predicted result is good enough
		struct
		{
			bool Enabled = false;
			KeyBind Bind;
			bool OnlyPinPulled = true;    // off: also pulls the pin and throws by itself while you just hold the nade

			bool Damage = true;           // HE: predicted damage to one enemy
			int MinDamage = 50;
			bool Lethal = true;           // HE: or enough to kill them

			bool Distance = false;        // molotov / incendiary: burns this close to an enemy
			float MaxDistance = 150.f;

			bool Flash = true;            // flash: blinds an enemy at least this long
			float MinFlashTime = 2.f;

			bool Extinguish = true;       // smoke: puts out a burning molotov
		} AutoRelease;
	} NadePred;
};

inline Config* GetConfig()
{
	static Config GConfig{};
	return &GConfig;
}
