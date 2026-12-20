// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2014 kwolekr, Ryan Kwolek <kwolekr@minetest.net>

#include "tests/unit/unit.h"

#include "src/engine/platform/base/exceptions.h"
#include "src/engine/build/define/content/objdef.h"

namespace {

/* Minimal implementation of ObjDef and ObjDefManager subclass */

class MyObjDef : public ObjDef
{
public:
	ObjDef *clone() const
	{
		auto def = new MyObjDef();
		ObjDef::cloneTo(def);
		def->testvalue = testvalue;
		return def;
	};

	u32 testvalue;
};

class MyObjDefManager : public ObjDefManager
{
public:
	MyObjDefManager(ObjDefType type) : ObjDefManager(NULL, type){};
	MyObjDefManager *clone() const
	{
		auto mgr = new MyObjDefManager();
		ObjDefManager::cloneTo(mgr);
		return mgr;
	};

protected:
	MyObjDefManager(){};
};

} // namespace

TEST_CASE("ObjDef: a handle holds its index, type and uid")
{
	u32 uid = 0;
	u32 index = 0;
	ObjDefType type = OBJDEF_GENERIC;

	ObjDefHandle handle = ObjDefManager::createHandle(9530, OBJDEF_ORE, 47);

	CHECK((ObjDefHandle)(0xAF507B55) == (ObjDefHandle)(handle));

	CHECK(ObjDefManager::decodeHandle(handle, &index, &type, &uid));

	CHECK((u32)(9530) == (u32)(index));
	CHECK((u32)(47) == (u32)(uid));
	CHECK((ObjDefHandle)(OBJDEF_ORE) == (ObjDefHandle)(type));
}

TEST_CASE("ObjDef: add, get, set and clear")
{
	ObjDefManager testmgr(NULL, OBJDEF_GENERIC);
	ObjDefHandle hObj0, hObj1, hObj2, hObj3;
	ObjDef *obj0, *obj1, *obj2, *obj3;

	CHECK((ObjDefType)(testmgr.getType()) == (ObjDefType)(OBJDEF_GENERIC));

	obj0 = new MyObjDef;
	obj0->name = "foobar";
	hObj0 = testmgr.add(obj0);
	CHECK(hObj0 != OBJDEF_INVALID_HANDLE);
	CHECK((u32)(obj0->index) == (u32)(0));

	obj1 = new MyObjDef;
	obj1->name = "FooBaz";
	hObj1 = testmgr.add(obj1);
	CHECK(hObj1 != OBJDEF_INVALID_HANDLE);
	CHECK((u32)(obj1->index) == (u32)(1));

	obj2 = new MyObjDef;
	obj2->name = "asdf";
	hObj2 = testmgr.add(obj2);
	CHECK(hObj2 != OBJDEF_INVALID_HANDLE);
	CHECK((u32)(obj2->index) == (u32)(2));

	obj3 = new MyObjDef;
	obj3->name = "foobaz";
	hObj3 = testmgr.add(obj3);
	CHECK(hObj3 == OBJDEF_INVALID_HANDLE);

	CHECK((size_t)(testmgr.getNumObjects()) == (size_t)(3));

	CHECK(testmgr.get(hObj0) == obj0);
	CHECK(testmgr.getByName("FOOBAZ") == obj1);

	CHECK(testmgr.set(hObj0, obj3) == obj0);
	CHECK(testmgr.get(hObj0) == obj3);
	delete obj0;

	testmgr.clear();
	CHECK((size_t)(testmgr.getNumObjects()) == (size_t)(0));
}

TEST_CASE("ObjDef: a clone keeps the class and the values")
{
	MyObjDefManager testmgr(OBJDEF_GENERIC);
	ObjDefManager *mgrcopy;
	MyObjDef *obj, *temp2;
	ObjDef *temp1;
	ObjDefHandle hObj;

	obj = new MyObjDef;
	obj->testvalue = 0xee00ff11;
	hObj = testmgr.add(obj);
	CHECK(hObj != OBJDEF_INVALID_HANDLE);

	mgrcopy = testmgr.clone();
	CHECK(mgrcopy);
	CHECK((ObjDefType)(mgrcopy->getType()) == (ObjDefType)(testmgr.getType()));
	CHECK((size_t)(mgrcopy->getNumObjects()) == (size_t)(testmgr.getNumObjects()));

	// 1) check that the same handle is still valid on the copy
	temp1 = mgrcopy->get(hObj);
	CHECK(temp1);
	CHECK(temp1 == mgrcopy->getRaw(0));
	// 2) check that the copy has the correct C++ class
	temp2 = dynamic_cast<MyObjDef *>(temp1);
	CHECK(temp2);
	// 3) check that it was correctly copied
	CHECK((u32)(obj->testvalue) == (u32)(temp2->testvalue));
	// 4) check that it was copied AT ALL (not the same)
	CHECK(obj != temp2);

	testmgr.clear();
	mgrcopy->clear();
	delete mgrcopy;
}
