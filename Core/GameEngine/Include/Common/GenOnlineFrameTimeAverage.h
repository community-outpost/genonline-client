#pragma once

/// The mean of the last frame times. The camera steps by it, because the time of one frame alone differs from the time
/// of the frame that shows the step, which moves the picture unevenly.
/// Every frame time has the same weight for as long as it is in the window, so the steps add up to the time that passed.
class GenOnlineFrameTimeAverage
{
public:
	// Eight frames hold a whole number of logic frames at 60, 120, 240 and 480 pictures per second, which cancels the longer frame that runs the logic.
	enum { Count = 8 };

	explicit GenOnlineFrameTimeAverage(float seconds = 0.0f) { fill(seconds); }

	void fill(float seconds)
	{
		for (int i = 0; i < Count; ++i)
			m_seconds[i] = seconds;
		m_next = 0;
	}

	void push(float seconds)
	{
		m_seconds[m_next] = seconds;
		m_next = (m_next + 1) % Count;
	}

	float get() const
	{
		float sum = 0.0f;
		for (int i = 0; i < Count; ++i)
			sum += m_seconds[i];
		return sum / (float)Count;
	}

private:
	float m_seconds[Count];
	int m_next;
};
