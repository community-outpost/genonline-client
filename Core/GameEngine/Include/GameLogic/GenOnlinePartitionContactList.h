/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2027 The Generals Online Team
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// FILE: GenOnlinePartitionContactList.h
// Author: Ronin, January 2027

#pragma once

#include "GameLogic/PartitionManager.h"

#include <vector>

// Two modules that share a partition cell, so their objects may touch.
struct PartitionContact
{
	PartitionData *m_obj;
	PartitionData *m_other;
	Int m_nextOfObj;		// the pair m_obj got before this one, -1 if none
	Int m_nextOfOther;	// the pair m_other got before this one, -1 if none
};

// The pairs of one logic step that are tested for a collision.
//
// The retail list allocates every pair and searches a hash table for it, which takes most of the frame once hundreds of
// objects stand on one spot. Here the pairs lie in one array and each links to the previous pair of both its modules,
// so a module marks the partners it already has once per search.
// The pairs are tested in the retail order, so logic stays CRC identical.
class PartitionContactList
{
public:
	PartitionContactList()
	{
		s_contacts.clear();
		++s_step;
	}

	// Marks obj and every partner it already has, and returns the mark.
	UnsignedInt beginPass(PartitionData *obj)
	{
		// 0 is the mark of a module that no pass has seen
		if (++s_pass == 0)
			s_pass = 1;

		obj->m_contactPass = s_pass;
		enterStep(obj);
		for (Int i = obj->m_firstContact; i >= 0; )
		{
			const PartitionContact &cd = s_contacts[i];
			const Bool isObj = (cd.m_obj == obj);
			PartitionData *partner = isObj ? cd.m_other : cd.m_obj;
			if (partner != nullptr)
				partner->m_contactPass = s_pass;
			i = isObj ? cd.m_nextOfObj : cd.m_nextOfOther;
		}
		return s_pass;
	}

	// The caller makes sure that the pair is new, see beginPass.
	void addToContactList(PartitionData *obj, PartitionData *other)
	{
		if (obj->getObject() == nullptr || other->getObject() == nullptr)
			return;

		enterStep(other);

		PartitionContact cd;
		cd.m_obj = obj;
		cd.m_other = other;
		cd.m_nextOfObj = obj->m_firstContact;
		cd.m_nextOfOther = other->m_firstContact;
		obj->m_firstContact = other->m_firstContact = (Int)s_contacts.size();
		s_contacts.push_back(cd);
	}

	void removeSpecificPartitionData(PartitionData *data)
	{
		// The other side stays because that module still follows its own pairs through this one.
		for (PartitionContact &cd : s_contacts)
		{
			if (cd.m_obj == data)
				cd.m_obj = nullptr;
			else if (cd.m_other == data)
				cd.m_other = nullptr;
		}
		data->m_firstContact = -1;
	}

	void processContactList();

private:
	static void enterStep(PartitionData *data)
	{
		if (data->m_contactStep != s_step)
		{
			data->m_contactStep = s_step;
			data->m_firstContact = -1;
		}
	}

	inline static std::vector<PartitionContact> s_contacts;	// oldest first, keeps its memory between the steps
	inline static UnsignedInt s_step = 0;
	inline static UnsignedInt s_pass = 0;
};
