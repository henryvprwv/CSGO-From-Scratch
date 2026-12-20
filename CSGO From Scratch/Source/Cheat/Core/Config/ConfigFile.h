#pragma once

#include <functional>
#include <string>
#include <vector>

// Saves / loads GetConfig() as "key = value" text files in Documents\CSGO From Scratch\Configs\<name>.cfg.
// Keys missing from a file keep their current value, so old configs still load after new options are added.
namespace ConfigFile
{
	std::string Folder();
	std::vector<std::string> List();     // config names, without .cfg, sorted

	bool Save(const std::string& Name);
	bool Load(const std::string& Name);
	bool Remove(const std::string& Name);

	void ResetToDefaults();

	// keeps letters, digits, space, '-' and '_'; empty if nothing usable is left
	std::string CleanName(const std::string& Name);

	// every saved option (colours left out), for the key binds
	enum class SettingType { Bool, Int, Float, KeyBind };
	void ForEachSetting(const std::function<void(const std::string& Name, void* Address, SettingType Type)>& Fn);
}
