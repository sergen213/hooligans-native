#pragma once
// XIIIBody and XIIIOrganization: lists of nodes that only point to an object. A body has the sprites that move together with its owner,
// an organization has what was registered with a control.
#include "ui/calls.h"

namespace hgn::ui {
namespace body {
Body* construct(Body*);
void do_clear(Body*);                             // destroys the sprites
void do_abort_reference_to(XIIIList*, XIIIObject*); // of an organization as well
XIIINode* attach(Body*, XIIISprite* part);        // the node; null when the sprite belongs to a body already
void detach(Body*, XIIISprite* part);
XIIINode* construct_part(XIIINode*);              // XIIIPart
} // namespace body

namespace organization {
XIIIList* construct(XIIIList*);
void do_clear(XIIIList*);
XIIINode* add(XIIIList*, XIIIObject*);            // null when it is there already
XIIINode* construct_member(XIIINode*);            // XIIIMember
addr set_data(XIIINode*, addr object);            // cannot be changed later. Of a part as well
} // namespace organization
} // namespace hgn::ui
