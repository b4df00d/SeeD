#pragma once



class Time
{
public:
	INT64 startTicks{};
	INT64 frequency{};
	float ticksPerMs{};

	INT64 currentTicks{};
	INT64 previousTicks{};
	INT64 deltaTicks{};

	float deltaSeconds{};		// what the frame simulates: the median of the last frames' times (MedianFrameSeconds)
	float fixedDeltaSeconds{};	// > 0: every frame lasts this long, however fast it rendered (scripted runs)
	float seconds{};

	static constexpr uint historySize = 11;
	std::array<float, historySize> history{};	// the last frames' measured seconds, oldest overwritten first
	uint historyNext{};

	void On()
	{
		ZoneScoped;
		// Check to see if this system supports high performance timers.
		QueryPerformanceFrequency((LARGE_INTEGER*)& frequency);
		if (frequency == 0)
		{
			return;
		}

		// Find out how many times the frequency counter ticks every millisecond.
		ticksPerMs = (float)(frequency / 1000);

		QueryPerformanceCounter((LARGE_INTEGER*)& startTicks);

		currentTicks = 0;
		deltaTicks = 0;
		history.fill(1.0f / 60.0f);

	}

	void Off()
	{
		ZoneScoped;
	}

	void Update()
	{
		ZoneScoped;

		previousTicks = currentTicks;

		QueryPerformanceCounter((LARGE_INTEGER*)& currentTicks);

		deltaTicks = currentTicks - previousTicks;

		deltaSeconds = fixedDeltaSeconds > 0.0f ? fixedDeltaSeconds : MedianFrameSeconds(deltaTicks / ticksPerMs / 1000.0f);

		seconds = (currentTicks - startTicks) / ticksPerMs / 1000.0f;
	}

private:
	// The CPU sometimes wakes up late from the GPU wait while the screen keeps its pace: one long
	// frame, then a short one. Simulating those times made the car jump then stall; the median drops them.
	float MedianFrameSeconds(float measured)
	{
		history[historyNext] = measured;
		historyNext = (historyNext + 1) % historySize;

		std::array<float, historySize> sorted = history;
		std::nth_element(sorted.begin(), sorted.begin() + historySize / 2, sorted.end());
		return sorted[historySize / 2];
	}
};
Time engineTime;