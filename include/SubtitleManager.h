#include <vector>
#include <unordered_map>
#include <string>
#include <shared_mutex>   // C++17
#include <optional>
#include "Configuration.h"

namespace Subtitles
{
	// struct SubtitleData
	// {
	// 	RE::ObjectRefHandle speaker;
	// 	RE::BSString subtitle;
	// 	float distance;
	// };
	class TranslatedSubtitle
	{
	public:
		static TranslatedSubtitle& Instance()
		{
			static TranslatedSubtitle inst;  // thread-safe (Meyers' singleton)
			return inst;
		}

		// записать/обновить перевод
		void set(std::string key, std::string value)
		{
			std::unique_lock lock(m_);
			dict_[std::move(key)] = std::move(value);
		}

		// получить перевод по ключу (копией)
		std::optional<std::string> get(const std::string& key) const
		{
			std::shared_lock lock(m_);
			if (auto it = dict_.find(key); it != dict_.end())
				return it->second;  // возвращаем копию, не ссылку!
			return std::nullopt;
		}

		// удалить
		void erase(const std::string& key)
		{
			std::unique_lock lock(m_);
			dict_.erase(key);
		}

		// сделать снимок для длинного перечисления без удержания мьютекса
		std::unordered_map<std::string, std::string> snapshot() const
		{
			std::shared_lock lock(m_);
			return dict_;  // копия
		}

	private:
		TranslatedSubtitle() = default;
		mutable std::shared_mutex m_;
		std::unordered_map<std::string, std::string> dict_;
	};
	
class LastSubtitle
	{
	public:
		static LastSubtitle& Instance() noexcept
		{
			static LastSubtitle ls;
			return ls;
		}

		std::string speaker;
		std::string subtitle;

		LastSubtitle(const LastSubtitle&) = delete;
		LastSubtitle& operator=(const LastSubtitle&) = delete;

	private:
		LastSubtitle() = default;
	};

	class SubtitleManager
	{
	public:
		static SubtitleManager* GetSingleton()
		{
			static SubtitleManager sm;
			return &sm;
		}

		static const char* GetDisplayName(RE::TESObjectREFR* ref);

		void AddSubtitle(RE::SubtitleInfo* info);
		void ShowSubtitles();

		// TODO: make configurable
		uint32_t maxDisplayedSubtitles = Subtitles::Configuration::GetSingleton()->numDisplayedSubtitles;

		std::vector<RE::SubtitleInfo*> activeSubtitles;

		bool isRussian(std::string text);

	protected:
		SubtitleManager() = default;
		~SubtitleManager() = default;

		SubtitleManager(const SubtitleManager&) = delete;
		SubtitleManager(SubtitleManager&&) = delete;
		SubtitleManager& operator=(const SubtitleManager&) = delete;
		SubtitleManager& operator=(SubtitleManager&&) = delete;
	};
}