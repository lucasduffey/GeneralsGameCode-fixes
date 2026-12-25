/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

#include <gtest/gtest.h>

#include "WWLib/mempool.h"

namespace
{
struct PooledObject
{
	void *Pointer;
	uint32 Value;
};
}

// The pool allocates blocks of 4 objects here, so this makes it link several blocks.
TEST(ObjectPool, ObjectsKeepTheirValues)
{
	const uint32 count = 14;
	ObjectPoolClass<PooledObject, 4> pool;
	PooledObject *objects[count];

	for (uint32 i = 0; i < count; ++i)
	{
		objects[i] = pool.Allocate_Object();
		EXPECT_EQ(reinterpret_cast<uintptr_t>(objects[i]) % alignof(PooledObject), 0u);
		objects[i]->Pointer = reinterpret_cast<void *>(~static_cast<uintptr_t>(i));
		objects[i]->Value = ~i;
	}

	for (uint32 i = 0; i < count; ++i)
	{
		EXPECT_EQ(objects[i]->Pointer, reinterpret_cast<void *>(~static_cast<uintptr_t>(i)));
		EXPECT_EQ(objects[i]->Value, ~i);
		pool.Free_Object(objects[i]);
	}
	// The destructor walks the list of blocks and frees them.
}
