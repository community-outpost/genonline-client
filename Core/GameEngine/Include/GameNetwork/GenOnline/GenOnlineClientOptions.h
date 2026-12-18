#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include "GameNetwork/GenOnline/json.hpp"

#define GENONLINE_CAMERA_DEFAULT_HEIGHT_KEY "default_height"
#define GENONLINE_CAMERA_DEFAULT_PITCH_KEY "default_pitch"
#define GENONLINE_CAMERA_DEFAULT_ANGLE_KEY "default_angle"

// The defaults and ranges of the settings.client.json settings of the camera and the observer overlay and of the legacy media setting.
namespace GenOnlineClientOptions
{
	// The camera rotate, pitch and zoom factors work like the ScrollFactor of the Options menu. The camera reads the whole number as
	// value / 100 and multiplies it by SCROLL_MULTIPLIER, so the default 50 is a neutral 1x multiplier. A value below 1 becomes 1.
	// The upper bound only keeps the whole number and its float exact, it is far above any usable speed.
	constexpr int CameraFactorDefault = 50;
	constexpr int CameraFactorMin = 1;
	constexpr int CameraFactorMax = 1000000;

	constexpr int ObserverFontSizeMin = 0;
	constexpr int ObserverFontSizeMax = 15;
	constexpr int ObserverStatsFontSizeDefault = 7;
	constexpr int ObserverNotificationFontSizeDefault = 10;
	constexpr bool ObserverNotificationDefault = true;

	constexpr bool LegacyMediaDefault = false;

	// Fullscreen and borderless waited for the vertical blank before the setting existed, so the default keeps that.
	constexpr bool VSyncDefault = true;

	// render.borderless_aspect in settings.client.json fills the desktop when set to "desktop" or pillarboxes and letterboxes a chosen aspect ratio at native pixels.
	constexpr const char* BorderlessAspectDefault = "desktop";

	inline bool IsValidBorderlessAspect(const std::string& aspect)
	{
		return aspect == "desktop" || aspect == "4:3" || aspect == "16:9" || aspect == "16:10" || aspect == "21:9";
	}

	inline std::string NormalizeBorderlessAspect(const std::string& aspect)
	{
		return IsValidBorderlessAspect(aspect) ? aspect : std::string(BorderlessAspectDefault);
	}

	// Returns the integer aspect ratio for a render.borderless_aspect setting, or (0, 0) for "desktop".
	inline void BorderlessAspectRatio(const std::string& aspect, int& numerator, int& denominator)
	{
		if (aspect == "4:3")
		{
			numerator = 4;
			denominator = 3;
		}
		else if (aspect == "16:9")
		{
			numerator = 16;
			denominator = 9;
		}
		else if (aspect == "16:10")
		{
			numerator = 16;
			denominator = 10;
		}
		else if (aspect == "21:9")
		{
			numerator = 21;
			denominator = 9;
		}
		else
		{
			numerator = 0;
			denominator = 0;
		}
	}

	// Returns the largest native pixel resolution of the target aspect that fits inside the desktop without adding bars on both axes, or the desktop size when unset.
	inline void ComputeBorderlessResolution(int desktopWidth, int desktopHeight, int aspectNum, int aspectDen, int& outWidth, int& outHeight)
	{
		if (desktopWidth <= 0 || desktopHeight <= 0 || aspectNum <= 0 || aspectDen <= 0)
		{
			outWidth = desktopWidth;
			outHeight = desktopHeight;
			return;
		}
		const long long desktopCross = static_cast<long long>(desktopWidth) * aspectDen;
		const long long aspectCross = static_cast<long long>(desktopHeight) * aspectNum;
		if (desktopCross == aspectCross)
		{
			outWidth = desktopWidth;
			outHeight = desktopHeight;
		}
		else if (desktopCross > aspectCross)
		{
			outHeight = desktopHeight;
			outWidth = std::clamp(static_cast<int>((aspectCross + aspectDen / 2) / aspectDen), 1, desktopWidth);
		}
		else
		{
			outWidth = desktopWidth;
			outHeight = std::clamp(static_cast<int>((desktopCross + aspectNum / 2) / aspectNum), 1, desktopHeight);
		}
	}

	inline void ComputeBorderlessResolution(int desktopWidth, int desktopHeight, const std::string& aspect, int& outWidth, int& outHeight)
	{
		int num = 0;
		int den = 0;
		BorderlessAspectRatio(aspect, num, den);
		ComputeBorderlessResolution(desktopWidth, desktopHeight, num, den, outWidth, outHeight);
	}

	struct LetterboxViewport
	{
		int left = 0;
		int top = 0;
		int right = 0;
		int bottom = 0;
	};

	// Centered pillarboxed or letterboxed viewport for presenting a game frame inside a window without stretching.
	inline LetterboxViewport ComputeLetterboxViewport(int windowWidth, int windowHeight, int gameWidth, int gameHeight)
	{
		LetterboxViewport vp;
		if (windowWidth <= 0 || windowHeight <= 0)
		{
			return vp;
		}
		if (gameWidth <= 0 || gameHeight <= 0)
		{
			vp.right = windowWidth;
			vp.bottom = windowHeight;
			return vp;
		}
		const long long winCross = static_cast<long long>(windowWidth) * gameHeight;
		const long long gameCross = static_cast<long long>(windowHeight) * gameWidth;
		if (winCross == gameCross)
		{
			vp.right = windowWidth;
			vp.bottom = windowHeight;
		}
		else if (winCross > gameCross)
		{
			const int destWidth = std::clamp(static_cast<int>((gameCross + gameHeight / 2) / gameHeight), 1, windowWidth);
			vp.left = (windowWidth - destWidth) / 2;
			vp.top = 0;
			vp.right = vp.left + destWidth;
			vp.bottom = windowHeight;
		}
		else
		{
			const int destHeight = std::clamp(static_cast<int>((winCross + gameWidth / 2) / gameWidth), 1, windowHeight);
			vp.left = 0;
			vp.top = (windowHeight - destHeight) / 2;
			vp.right = windowWidth;
			vp.bottom = vp.top + destHeight;
		}
		return vp;
	}

	inline float CameraFactorToReal(int factor)
	{
		return factor / 100.0f;
	}

	// Rounds a camera factor to a whole number of at least 1.
	inline int ClampCameraFactor(double factor)
	{
		if (!std::isfinite(factor))
		{
			return CameraFactorDefault;
		}
		const double clamped = std::clamp(factor, static_cast<double>(CameraFactorMin), static_cast<double>(CameraFactorMax));
		return static_cast<int>(std::lround(clamped));
	}

	// The view a match starts with, saved by Save as default in the camera menu. The height is in world units above the ground,
	// the pitch and angle in degrees. The view applies its own height and pitch limits on top.
	struct CameraDefaultView
	{
		bool saved = false;
		float height = 0.0f;
		float pitch = 0.0f;
		float angle = 0.0f;
	};

	// Reads the default view of a camera object. All three keys must be finite numbers and the height above 0, else no view is saved.
	inline CameraDefaultView ReadCameraDefaultView(const nlohmann::json& camera)
	{
		CameraDefaultView view;
		if (!camera.is_object())
		{
			return view;
		}
		const char* keys[] = { GENONLINE_CAMERA_DEFAULT_HEIGHT_KEY, GENONLINE_CAMERA_DEFAULT_PITCH_KEY, GENONLINE_CAMERA_DEFAULT_ANGLE_KEY };
		double values[3];
		for (int i = 0; i < 3; ++i)
		{
			const auto it = camera.find(keys[i]);
			if (it == camera.end() || !it->is_number() || !std::isfinite(it->get<double>()))
			{
				return view;
			}
			values[i] = it->get<double>();
		}
		if (values[0] <= 0.0)
		{
			return view;
		}
		double angle = std::fmod(values[2], 360.0);
		if (angle < 0.0)
		{
			angle += 360.0;
		}
		view.saved = true;
		view.height = static_cast<float>(values[0]);
		view.pitch = static_cast<float>(std::clamp(values[1], 1.0, 89.9));
		view.angle = static_cast<float>(angle);
		return view;
	}

	// Drops the fraction of an observer font size and clamps it to 0 to 15.
	inline int ClampObserverFontSize(double size)
	{
		if (!std::isfinite(size))
		{
			return ObserverFontSizeMin;
		}
		const double clamped = std::clamp(size, static_cast<double>(ObserverFontSizeMin), static_cast<double>(ObserverFontSizeMax));
		return static_cast<int>(clamped);
	}
}
