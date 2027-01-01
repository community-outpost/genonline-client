#pragma once

/// The object a camera locked on `locked` shows: the outermost container while the unit is inside one, else the unit.
/// The lock itself stays on the unit, so the camera returns to it when it leaves the container.
template <typename ObjectType>
ObjectType* GenOnlineCameraFollowObject(ObjectType* locked)
{
	while (locked != nullptr && locked->getContainedBy() != nullptr)
	{
		locked = locked->getContainedBy();
	}
	return locked;
}
