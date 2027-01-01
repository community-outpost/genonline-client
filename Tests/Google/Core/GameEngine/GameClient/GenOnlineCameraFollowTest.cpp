#include <gtest/gtest.h>

#include "GameClient/GenOnlineCameraFollow.h"

namespace
{
	struct FakeObject
	{
		FakeObject* container = nullptr;
		FakeObject* getContainedBy() const { return container; }
	};
}

TEST(GenOnlineCameraFollow, FollowsTheUnitWhileItIsOutside)
{
	FakeObject unit;
	EXPECT_EQ(GenOnlineCameraFollowObject(&unit), &unit);
	EXPECT_EQ(GenOnlineCameraFollowObject<FakeObject>(nullptr), nullptr);
}

TEST(GenOnlineCameraFollow, FollowsTheContainerAndReturnsToTheUnitAfterTheExit)
{
	FakeObject unit, transport;
	unit.container = &transport;
	EXPECT_EQ(GenOnlineCameraFollowObject(&unit), &transport);
	unit.container = nullptr;
	EXPECT_EQ(GenOnlineCameraFollowObject(&unit), &unit);
}

TEST(GenOnlineCameraFollow, FollowsTheOutermostOfNestedContainers)
{
	FakeObject unit, humvee, chinook;
	unit.container = &humvee;
	humvee.container = &chinook;
	EXPECT_EQ(GenOnlineCameraFollowObject(&unit), &chinook);
	humvee.container = nullptr;
	EXPECT_EQ(GenOnlineCameraFollowObject(&unit), &humvee);
}
