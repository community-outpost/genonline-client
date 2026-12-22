#include <gtest/gtest.h>

#include "Common/GenOnlineFrameTimeAverage.h"

namespace
{
const int Count = GenOnlineFrameTimeAverage::Count;
}

TEST(GenOnlineFrameTimeAverage, AnEvenFrameTimeIsReturnedUnchanged)
{
	for (float seconds : {1.0f / 30.0f, 1.0f / 60.0f, 1.0f / 144.0f, 1.0f / 240.0f, 1.0f / 1000.0f})
	{
		GenOnlineFrameTimeAverage average(seconds);
		for (int i = 0; i < 100; ++i)
		{
			average.push(seconds);
			EXPECT_FLOAT_EQ(average.get(), seconds);
		}
	}
}

TEST(GenOnlineFrameTimeAverage, StartsAtFullSpeedWithoutEasing)
{
	GenOnlineFrameTimeAverage average(0.004f);
	EXPECT_FLOAT_EQ(average.get(), 0.004f);
}

TEST(GenOnlineFrameTimeAverage, ALongerLogicFrameGivesEvenSteps)
{
	// 240 pictures per second with the logic in every fourth frame.
	const float pattern[4] = {0.0035f, 0.0035f, 0.0035f, 0.006f};
	GenOnlineFrameTimeAverage average(0.004f);
	for (int i = 0; i < Count; ++i)
		average.push(pattern[i % 4]);
	for (int i = 0; i < 100; ++i)
	{
		average.push(pattern[i % 4]);
		EXPECT_NEAR(average.get(), 0.004125f, 1e-7f);
	}
}

TEST(GenOnlineFrameTimeAverage, StepsAddUpToTheTimeThatPassed)
{
	const float rest = 0.004f;
	GenOnlineFrameTimeAverage average(rest);
	double passed = 0.0;
	double stepped = 0.0;
	unsigned int seed = 12345u;
	const int unevenFrames = 1000;
	for (int i = 0; i < unevenFrames + Count - 1; ++i)
	{
		float seconds = rest;
		if (i < unevenFrames)
		{
			// Frame times between 2 and 10 ms, and a stall of 150 ms now and then.
			seed = seed * 1664525u + 1013904223u;
			seconds = 0.002f + 0.008f * (float)(seed >> 8) / 16777216.0f;
			if (i % 97 == 0)
				seconds = 0.15f;
		}
		average.push(seconds);
		passed += seconds;
		stepped += average.get();
	}
	EXPECT_NEAR(stepped, passed, 1e-4);
}

TEST(GenOnlineFrameTimeAverage, FillForgetsOlderFrames)
{
	GenOnlineFrameTimeAverage average(0.1f);
	average.push(0.2f);
	average.fill(0.01f);
	EXPECT_FLOAT_EQ(average.get(), 0.01f);
}
