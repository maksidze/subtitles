#include "SubtitleManager.h"
#include "NPCNameProvider.h"
#include "TaskRunner.h"
#include "httplib.h"

namespace Subtitles
{


	const char* SubtitleManager::GetDisplayName(RE::TESObjectREFR* ref)
	{
		if (auto actor = ref->As<RE::Actor>(); actor) {
			return NPCNameProvider::GetSingleton()->GetName(actor);
		} else {
			return ref->GetName();
		}
	}

	void SubtitleManager::AddSubtitle(RE::SubtitleInfo* info)
	{
		if (!info) {
			return;
		}

		activeSubtitles.push_back(info);
	}

	void SubtitleManager::ShowSubtitles()
	{
		auto hudMenu1 = RE::UI::GetSingleton()->GetMenu<RE::HUDMenu>(RE::HUDMenu::MENU_NAME);
		auto root1 = hudMenu1->GetRuntimeData().root;
		bool has_subtitles = !activeSubtitles.empty();
		if (!has_subtitles) {
			root1.Invoke("HideSubtitle", nullptr, nullptr, 0);
			return;
		}
		for (auto info : activeSubtitles) {
			std::string subtitle = info->subtitle.c_str();
			if (subtitle.empty()) {
				continue;
			}

			std::string speaker;
			if (const auto speakerRefPtr = info->speaker.get()) {
				if (const auto speakerRef = speakerRefPtr.get()) {
					// Предполагаю, что GetDisplayName возвращает const char*; копируем в std::string
					speaker = GetDisplayName(speakerRef);
				}
			}
			// Check if last subtitle already shown
			//if (LastSubtitle::Instance().speaker == speaker && LastSubtitle::Instance().subtitle == subtitle) {
			//	SKSE::log::info("Skipping duplicate subtitle speaker='{}' subtitle='{}'", speaker, subtitle);
			//	continue;
			//}

			// save last subtitle
			LastSubtitle::Instance().speaker = speaker;
			LastSubtitle::Instance().subtitle = subtitle;
			SKSE::log::info("Subtitle speaker='{}' subtitle='{}'", speaker, subtitle);

			// if subtitle is Russian, skip translation
			if (isRussian(subtitle) || subtitle.starts_with("x ")) {
				SKSE::log::info("Skipping translation for Russian subtitle='{}'", subtitle);
				subtitle = (speaker.empty() ? "" : speaker + ": ") + subtitle;
				subtitle = "- " + subtitle;
				activeSubtitles.clear();
				RE::GFxValue asStr(subtitle.c_str());
				root1.Invoke("ShowSubtitle", nullptr, &asStr, 1);
				continue;
			}
			// check for translation
			if (auto translated = TranslatedSubtitle::Instance().get(subtitle)) {
				SKSE::log::info("Using cached translation subtitle='{}'", *translated);
				if (*translated != "<PROCESSING>") {
					subtitle = *translated;
					subtitle = "+ " + (speaker.empty() ? "" : speaker + ": ") + subtitle;
				} else {
					subtitle = "x " + (speaker.empty() ? "" : speaker + ": ") + subtitle;
				}
			} else {
				SKSE::log::info("No cached translation for subtitle='{}'", subtitle);
				TranslatedSubtitle::Instance().set(subtitle, "<PROCESSING>");
				std::thread([speaker = std::move(speaker), subtitle = std::move(subtitle)] {
					try {
						httplib::Client cli("http://127.0.0.1:8551");
						httplib::Params params{
							{ "speaker", speaker },
							{ "subtitle", subtitle }
						};
						cli.set_connection_timeout(5, 0);
						cli.set_read_timeout(5, 0);
						if (auto res = cli.Post("/subtitle", params)) {
							SKSE::log::info("HTTP {} bytes={}", res->status, res->body.size());

							// parse JSON
							/*
						* {
							"ok": True,
							"received": {
								"speaker": speaker,
								"subtitle": subtitle,
							}
						}
						*/
							auto json = nlohmann::json::parse(res->body, nullptr, false);
							if (json.is_discarded()) {
								SKSE::log::warn("HTTP invalid JSON");
								return;
							}
							auto received = json.find("received");
							if (received == json.end()) {
								SKSE::log::warn("HTTP missing 'received'");
								return;
							}
							auto speakerIt = received->find("speaker");
							auto subtitleIt = received->find("subtitle");
							if (speakerIt == received->end() || subtitleIt == received->end()) {
								SKSE::log::warn("HTTP missing 'speaker' or 'subtitle'");
								return;
							}
							std::string receivedSpeaker = *speakerIt;
							std::string receivedSubtitle = *subtitleIt;
							SKSE::log::info("HTTP received speaker='{}' subtitle='{}'", receivedSpeaker, receivedSubtitle);
						
							// result string - "speaker: subtitle"
							std::string result;
							if (!receivedSpeaker.empty()) {
								result = "* " + receivedSpeaker + ": " + receivedSubtitle;
							} else {
								result = "* " + receivedSubtitle;
							}

							TaskRunner::RunAsync([result = std::move(result), subtitle = std::move(subtitle), receivedSubtitle = std::move(receivedSubtitle)]() {
								TranslatedSubtitle::Instance().set(subtitle, receivedSubtitle);
								auto hudMenu = RE::UI::GetSingleton()->GetMenu<RE::HUDMenu>(RE::HUDMenu::MENU_NAME);
								auto root = hudMenu->GetRuntimeData().root;
								RE::GFxValue asStr(result.c_str());
								root.Invoke("ShowSubtitle", nullptr, &asStr, 1);
							});
						} else {
							SKSE::log::warn("HTTP failed: {}", (int)res.error());
							TranslatedSubtitle::Instance().erase(subtitle);
						}
					} catch (...) {
						SKSE::log::warn("HTTP exception");
					}
				}).detach();
				subtitle = "x " + (speaker.empty() ? "" : speaker + ": ") + subtitle;
			}

			activeSubtitles.clear();

			RE::GFxValue asStr1(subtitle.c_str());

			TaskRunner::RunAsync([]() {
				SKSE::log::info("Async task running");
			});

			root1.Invoke("ShowSubtitle", nullptr, &asStr1, 1);
		}
	}

	bool SubtitleManager::isRussian(std::string text)
	{
		for (char c : text) {
			if ((unsigned char)c >= 0x80) {
				return true;
			}
		}
		return false;
	}

	//void SubtitleManager::ShowSubtitles1()
	//	auto iniSettings = RE::INISettingCollection::GetSingleton();
	//	float maxSubtitleDistance = iniSettings->GetSetting("fMaxSubtitleDistance:Interface")->GetFloat();
	//	bool showSpeakerName = iniSettings->GetSetting("bShowSubtitleSpeakerName:Interface")->GetBool();
	//	uint32_t speakerNameColor = iniSettings->GetSetting("iSubtitleSpeakerNameColor:Interface")->GetUInt();

	//	constexpr const char* speakerNameFmtString = "<font color='#{:06X}'>{}</font>: {}";
	//	constexpr const char* speakerNameFmtColorText = "<font color='#{:06X}'>{}</font>: <font color='#{}'>{}</font>";
	//	constexpr const char* noSpeakerNameFmtColorText = "<font color='#{}'>{}</font>";

	//	// avoid the flickering in combat issue
	//	std::sort(activeSubtitles.begin(), activeSubtitles.end(), [](RE::SubtitleInfo*& a, RE::SubtitleInfo*& b) {
	//		if (a->targetDistance < b->targetDistance)
	//			return true;
	//		if (a->targetDistance > b->targetDistance)
	//			return false;
	//		auto ptrA = a->speaker.get().get();
	//		auto ptrB = b->speaker.get().get();
	//		if (ptrA < ptrB)
	//			return true;
	//		if (ptrA > ptrB)
	//			return false;
	//		return strcmp(a->subtitle.c_str(), b->subtitle.c_str()) < 0;
	//	});

	//	std::stringstream bigSubtitle{};

	//	bool first = true;
	//	uint32_t numDisplayed = 0;
	//	float closest = INFINITY;
	//	for (auto info : activeSubtitles) {
	//		if (numDisplayed >= maxDisplayedSubtitles) {
	//			break;
	//		}

	//		// activeSubtitles is sorted by distance, so this will only happen on the first subtitle
	//		if (info->targetDistance < closest) {
	//			closest = info->targetDistance;
	//		}

	//		// `targetDistance` is the squared distance
	//		if (info && (info->forceDisplay || info->targetDistance < maxSubtitleDistance * maxSubtitleDistance)) {
	//			if (!first) {
	//				bigSubtitle << "<br>";
	//			}

	//			// Talking Activators don't have a name, so handle that gracefully
	//			const char* speakerName = "";
	//			if (const auto speakerRefPtr = info->speaker.get(); speakerRefPtr) {
	//				if (const auto speakerRef = speakerRefPtr.get(); speakerRef) {
	//					speakerName = GetDisplayName(speakerRef);
	//				}
	//			}

	//			if (showSpeakerName && speakerName && speakerName[0]) {
	//				if (Configuration::GetSingleton()->dimBackgroundSubtitles) {
	//					// Do it this way so we can handle the case where two subtitles have the same distance
	//					if (info->targetDistance == closest) {
	//						bigSubtitle << std::format(
	//							speakerNameFmtColorText,
	//							speakerNameColor,
	//							speakerName,
	//							Configuration::GetSingleton()->foregroundSubtitleColor,
	//							info->subtitle.c_str());
	//					} else {
	//						bigSubtitle << std::format(
	//							speakerNameFmtColorText,
	//							speakerNameColor,
	//							speakerName,
	//							Configuration::GetSingleton()->backgroundSubtitleColor,
	//							info->subtitle.c_str());
	//					}
	//				} else {
	//					bigSubtitle << std::format(speakerNameFmtString, speakerNameColor, speakerName, info->subtitle.c_str());
	//				}
	//			} else {
	//				if (Configuration::GetSingleton()->dimBackgroundSubtitles) {
	//					if (info->targetDistance == closest) {
	//						bigSubtitle << std::format(
	//							noSpeakerNameFmtColorText,
	//							Configuration::GetSingleton()->foregroundSubtitleColor,
	//							info->subtitle.c_str());
	//					} else {
	//						bigSubtitle << std::format(
	//							noSpeakerNameFmtColorText,
	//							Configuration::GetSingleton()->backgroundSubtitleColor,
	//							info->subtitle.c_str());
	//					}
	//				} else {
	//					bigSubtitle << info->subtitle.c_str();
	//				}
	//			}
	//			numDisplayed += 1;

	//			first = false;
	//		}
	//	}

	//	activeSubtitles.clear();

	//	auto hudMenu = RE::UI::GetSingleton()->GetMenu<RE::HUDMenu>(RE::HUDMenu::MENU_NAME);
	//	auto root = hudMenu->GetRuntimeData().root;

	//	if (bigSubtitle.str().length() > 0) {
	//		RE::GFxValue asStr(bigSubtitle.str().c_str());
	//		root.Invoke("ShowSubtitle", nullptr, &asStr, 1);
	//	} else {
	//		root.Invoke("HideSubtitle", nullptr, nullptr, 0);
	//	}
	// }
}