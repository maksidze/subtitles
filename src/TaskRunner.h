#pragma once

#include "RE/Skyrim.h"
#include "SKSE/SKSE.h"

namespace Subtitles
{
	class TaskRunner
	{
	public:
		// Добавить задачу
		static void RunAsync(std::function<void()> task);
	};
}