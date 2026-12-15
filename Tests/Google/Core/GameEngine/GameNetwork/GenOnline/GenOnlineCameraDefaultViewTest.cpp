#include <gtest/gtest.h>

#include "GameNetwork/GenOnline/GenOnlineClientOptions.h"

using GenOnlineClientOptions::ReadCameraDefaultView;

TEST(GenOnlineCameraDefaultView, ReadsAllThreeValues)
{
	const auto view = ReadCameraDefaultView({{"default_height", 280.0}, {"default_pitch", 45.5}, {"default_angle", 90.0}});
	EXPECT_TRUE(view.saved);
	EXPECT_FLOAT_EQ(view.height, 280.0f);
	EXPECT_FLOAT_EQ(view.pitch, 45.5f);
	EXPECT_FLOAT_EQ(view.angle, 90.0f);
}

TEST(GenOnlineCameraDefaultView, MissingOrInvalidValueSavesNoView)
{
	EXPECT_FALSE(ReadCameraDefaultView(nlohmann::json::object()).saved);
	EXPECT_FALSE(ReadCameraDefaultView({{"default_height", 280.0}, {"default_pitch", 45.0}}).saved);
	EXPECT_FALSE(ReadCameraDefaultView({{"default_height", "280"}, {"default_pitch", 45.0}, {"default_angle", 0.0}}).saved);
	EXPECT_FALSE(ReadCameraDefaultView({{"default_height", 0.0}, {"default_pitch", 45.0}, {"default_angle", 0.0}}).saved);
	EXPECT_FALSE(ReadCameraDefaultView(nlohmann::json::array()).saved);
}

TEST(GenOnlineCameraDefaultView, ClampsPitchAndWrapsAngle)
{
	const auto view = ReadCameraDefaultView({{"default_height", 300.0}, {"default_pitch", 120.0}, {"default_angle", -30.0}});
	EXPECT_TRUE(view.saved);
	EXPECT_FLOAT_EQ(view.pitch, 89.9f);
	EXPECT_FLOAT_EQ(view.angle, 330.0f);
	EXPECT_FLOAT_EQ(ReadCameraDefaultView({{"default_height", 300.0}, {"default_pitch", -5.0}, {"default_angle", 725.0}}).angle, 5.0f);
	EXPECT_FLOAT_EQ(ReadCameraDefaultView({{"default_height", 300.0}, {"default_pitch", -5.0}, {"default_angle", 725.0}}).pitch, 1.0f);
}

TEST(GenOnlineBorderlessAspect, NormalizesAllowedValuesOnly)
{
	EXPECT_EQ(GenOnlineClientOptions::NormalizeBorderlessAspect("desktop"), "desktop");
	EXPECT_EQ(GenOnlineClientOptions::NormalizeBorderlessAspect("4:3"), "4:3");
	EXPECT_EQ(GenOnlineClientOptions::NormalizeBorderlessAspect("16:9"), "16:9");
	EXPECT_EQ(GenOnlineClientOptions::NormalizeBorderlessAspect("16:10"), "16:10");
	EXPECT_EQ(GenOnlineClientOptions::NormalizeBorderlessAspect("21:9"), "21:9");
	EXPECT_EQ(GenOnlineClientOptions::NormalizeBorderlessAspect("32:9"), "desktop");
	EXPECT_EQ(GenOnlineClientOptions::NormalizeBorderlessAspect(""), "desktop");
}

TEST(GenOnlineBorderlessAspect, ComputesNativeFitResolutionForUltrawide)
{
	int w = 0, h = 0;
	GenOnlineClientOptions::ComputeBorderlessResolution(7680, 2160, "21:9", w, h);
	EXPECT_EQ(w, 5040);
	EXPECT_EQ(h, 2160);

	GenOnlineClientOptions::ComputeBorderlessResolution(5120, 1440, "21:9", w, h);
	EXPECT_EQ(w, 3360);
	EXPECT_EQ(h, 1440);

	GenOnlineClientOptions::ComputeBorderlessResolution(7680, 2160, "16:9", w, h);
	EXPECT_EQ(w, 3840);
	EXPECT_EQ(h, 2160);

	GenOnlineClientOptions::ComputeBorderlessResolution(7680, 2160, "16:10", w, h);
	EXPECT_EQ(w, 3456);
	EXPECT_EQ(h, 2160);

	GenOnlineClientOptions::ComputeBorderlessResolution(7680, 2160, "4:3", w, h);
	EXPECT_EQ(w, 2880);
	EXPECT_EQ(h, 2160);

	GenOnlineClientOptions::ComputeBorderlessResolution(7680, 2160, "desktop", w, h);
	EXPECT_EQ(w, 7680);
	EXPECT_EQ(h, 2160);
}

TEST(GenOnlineBorderlessAspect, ComputesLetterboxAndPillarboxResolutions)
{
	int w = 0, h = 0;
	GenOnlineClientOptions::ComputeBorderlessResolution(1920, 1200, "16:9", w, h);
	EXPECT_EQ(w, 1920);
	EXPECT_EQ(h, 1080);

	GenOnlineClientOptions::ComputeBorderlessResolution(1600, 1200, "16:9", w, h);
	EXPECT_EQ(w, 1600);
	EXPECT_EQ(h, 900);

	GenOnlineClientOptions::ComputeBorderlessResolution(1920, 1080, "4:3", w, h);
	EXPECT_EQ(w, 1440);
	EXPECT_EQ(h, 1080);
}

TEST(GenOnlineBorderlessAspect, ComputesCenteredLetterboxViewport)
{
	const auto pillarbox = GenOnlineClientOptions::ComputeLetterboxViewport(7680, 2160, 3840, 2160);
	EXPECT_EQ(pillarbox.left, 1920);
	EXPECT_EQ(pillarbox.top, 0);
	EXPECT_EQ(pillarbox.right, 5760);
	EXPECT_EQ(pillarbox.bottom, 2160);

	const auto letterbox = GenOnlineClientOptions::ComputeLetterboxViewport(1920, 1200, 1920, 1080);
	EXPECT_EQ(letterbox.left, 0);
	EXPECT_EQ(letterbox.top, 60);
	EXPECT_EQ(letterbox.right, 1920);
	EXPECT_EQ(letterbox.bottom, 1140);

	const auto pillarbox21 = GenOnlineClientOptions::ComputeLetterboxViewport(7680, 2160, 5040, 2160);
	EXPECT_EQ(pillarbox21.left, 1320);
	EXPECT_EQ(pillarbox21.top, 0);
	EXPECT_EQ(pillarbox21.right, 6360);
	EXPECT_EQ(pillarbox21.bottom, 2160);

	const auto full = GenOnlineClientOptions::ComputeLetterboxViewport(7680, 2160, 7680, 2160);
	EXPECT_EQ(full.left, 0);
	EXPECT_EQ(full.top, 0);
	EXPECT_EQ(full.right, 7680);
	EXPECT_EQ(full.bottom, 2160);
}
