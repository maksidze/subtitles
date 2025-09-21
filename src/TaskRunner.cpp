#include "TaskRunner.h"

namespace Subtitles
{
	void TaskRunner::RunAsync(std::function<void()> task)
	{
		auto taskInterface = SKSE::GetTaskInterface();
		if (taskInterface) {
			taskInterface->AddTask(task);
		} else {
			SKSE::log::error("TaskInterface not available!");
		}
	}
}