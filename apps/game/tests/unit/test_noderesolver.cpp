// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2014 kwolekr, Ryan Kwolek <kwolekr@minetest.net>

#include "tests/unit/unit.h"

#include "src/engine/platform/util/math/numeric.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/build/define/content/nodedef.h"

#include <algorithm>


namespace {

class Foobar : public NodeResolver {
public:
	const NodeDefManager *ndefOf() const { return m_ndef; }

	void resolveNodeNames();

	content_t test_nr_node1;
	content_t test_nr_node2;
	content_t test_nr_node3;
	content_t test_nr_node4;
	content_t test_nr_node5;
	std::vector<content_t> test_nr_list;
	std::vector<content_t> test_nr_list_group;
	std::vector<content_t> test_nr_list_required;
	std::vector<content_t> test_nr_list_empty;
};

class Foobaz : public NodeResolver {
public:
	void resolveNodeNames();

	content_t test_content1;
	content_t test_content2;
};

} // namespace

////////////////////////////////////////////////////////////////////////////////

void Foobar::resolveNodeNames()
{
	CHECK(getIdFromNrBacklog(&test_nr_node1, "", CONTENT_IGNORE) == true);
	CHECK(getIdsFromNrBacklog(&test_nr_list) == true);
	CHECK(getIdsFromNrBacklog(&test_nr_list_group) == true);
	CHECK(getIdsFromNrBacklog(&test_nr_list_required,
		true, CONTENT_AIR) == false);
	CHECK(getIdsFromNrBacklog(&test_nr_list_empty) == true);

	CHECK(getIdFromNrBacklog(&test_nr_node2, "", CONTENT_IGNORE) == true);
	CHECK(getIdFromNrBacklog(&test_nr_node3,
		"default:brick", CONTENT_IGNORE) == true);
	CHECK(getIdFromNrBacklog(&test_nr_node4,
		"default:gobbledygook", CONTENT_AIR) == false);
	CHECK(getIdFromNrBacklog(&test_nr_node5, "", CONTENT_IGNORE) == false);
}


void Foobaz::resolveNodeNames()
{
	CHECK(getIdFromNrBacklog(&test_content1, "", CONTENT_IGNORE) == true);
	CHECK(getIdFromNrBacklog(&test_content2, "", CONTENT_IGNORE) == false);
}


TEST_CASE("NodeResolver: names are resolved to content")
{
	unit::Defs defs;
	NodeDefManager *ndef = (NodeDefManager *)defs.getNodeDefManager();
	ndef->resetNodeResolveState();

	Foobar foobar;
	size_t i;

	foobar.m_nodenames.emplace_back("default:torch");

	foobar.m_nodenames.emplace_back("default:dirt_with_grass");
	foobar.m_nodenames.emplace_back("default:water");
	foobar.m_nodenames.emplace_back("default:abloobloobloo");
	foobar.m_nodenames.emplace_back("default:stone");
	foobar.m_nodenames.emplace_back("default:shmegoldorf");
	foobar.m_nnlistsizes.push_back(5);

	foobar.m_nodenames.emplace_back("group:liquids");
	foobar.m_nnlistsizes.push_back(1);

	foobar.m_nodenames.emplace_back("default:warf");
	foobar.m_nodenames.emplace_back("default:stone");
	foobar.m_nodenames.emplace_back("default:bloop");
	foobar.m_nnlistsizes.push_back(3);

	foobar.m_nnlistsizes.push_back(0);

	foobar.m_nodenames.emplace_back("default:brick");
	foobar.m_nodenames.emplace_back("default:desert_stone");
	foobar.m_nodenames.emplace_back("default:shnitzle");

	ndef->pendNodeResolve(&foobar);
	CHECK(foobar.ndefOf() == ndef);

	ndef->setNodeRegistrationStatus(true);
	ndef->runNodeResolveCallbacks();

	// Check that we read single nodes successfully
	CHECK((content_t)(foobar.test_nr_node1) == (content_t)(defs.content.torch));
	CHECK((content_t)(foobar.test_nr_node2) == (content_t)(defs.content.brick));
	CHECK((content_t)(foobar.test_nr_node3) == (content_t)(defs.content.brick));
	CHECK((content_t)(foobar.test_nr_node4) == (content_t)(CONTENT_AIR));
	CHECK((content_t)(foobar.test_nr_node5) == (content_t)(CONTENT_IGNORE));

	// Check that we read all the regular list items
	static const content_t expected_test_nr_list[] = {
		defs.content.grass,
		defs.content.water,
		defs.content.stone,
	};
	CHECK((size_t)(foobar.test_nr_list.size()) == (size_t)(3));
	for (i = 0; i != foobar.test_nr_list.size(); i++)
		CHECK((content_t)(foobar.test_nr_list[i]) == (content_t)(expected_test_nr_list[i]));

	// Check that we read all the list items that were from a group entry
	static const content_t expected_test_nr_list_group[] = {
		defs.content.water,
		defs.content.lava,
	};
	CHECK((size_t)(foobar.test_nr_list_group.size()) == (size_t)(2));
	for (i = 0; i != foobar.test_nr_list_group.size(); i++) {
		CHECK(CONTAINS(foobar.test_nr_list_group,
			expected_test_nr_list_group[i]));
	}

	// Check that we read all the items we're able to in a required list
	static const content_t expected_test_nr_list_required[] = {
		CONTENT_AIR,
		defs.content.stone,
		CONTENT_AIR,
	};
	CHECK((size_t)(foobar.test_nr_list_required.size()) == (size_t)(3));
	for (i = 0; i != foobar.test_nr_list_required.size(); i++)
		CHECK((content_t)(foobar.test_nr_list_required[i]) == (content_t)(expected_test_nr_list_required[i]));

	// Check that the edge case of 0 is successful
	CHECK((size_t)(foobar.test_nr_list_empty.size()) == (size_t)(0));
}


TEST_CASE("NodeResolver: a pending resolve can be cancelled")
{
	unit::Defs defs;
	NodeDefManager *ndef = (NodeDefManager *)defs.getNodeDefManager();
	ndef->resetNodeResolveState();

	Foobaz foobaz1;
	foobaz1.test_content1 = 1234;
	foobaz1.test_content2 = 5678;
	foobaz1.m_nodenames.emplace_back("default:dirt_with_grass");
	foobaz1.m_nodenames.emplace_back("default:abloobloobloo");
	ndef->pendNodeResolve(&foobaz1);

	Foobaz foobaz2;
	foobaz2.test_content1 = 1234;
	foobaz2.test_content2 = 5678;
	foobaz2.m_nodenames.emplace_back("default:dirt_with_grass");
	foobaz2.m_nodenames.emplace_back("default:abloobloobloo");
	ndef->pendNodeResolve(&foobaz2);

	ndef->cancelNodeResolveCallback(&foobaz1);

	ndef->setNodeRegistrationStatus(true);
	ndef->runNodeResolveCallbacks();

	CHECK(foobaz1.test_content1 == 1234);
	CHECK(foobaz1.test_content2 == 5678);
	CHECK(foobaz2.test_content1 == defs.content.grass);
	CHECK(foobaz2.test_content2 == CONTENT_IGNORE);
}
