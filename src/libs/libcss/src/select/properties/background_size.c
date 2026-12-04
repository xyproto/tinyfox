/*
 * This file is part of LibCSS.
 * Licensed under the MIT License,
 * http://www.opensource.org/licenses/mit-license.php
 */

#include "bytecode/bytecode.h"
#include "bytecode/opcodes.h"
#include "select/propset.h"
#include "select/propget.h"
#include "utils/utils.h"
#include "select/properties/properties.h"
#include "select/properties/helpers.h"

css_error css__cascade_background_size(uint32_t opv,
				       css_style *style,
				       css_select_state *state)
{
	uint8_t type = CSS_BACKGROUND_SIZE_INHERIT;
	css_fixed width = -1, height = -1;
	uint32_t wu = UNIT_PX, hu = UNIT_PX;

	if (!hasFlagValue(opv)) {
		switch (getValue(opv)) {
		case BACKGROUND_SIZE_SET:
			type = CSS_BACKGROUND_SIZE_SET;
			width = *((css_fixed *)style->bytecode);
			advance_bytecode(style, sizeof(width));
			wu = *((uint32_t *)style->bytecode);
			advance_bytecode(style, sizeof(wu));
			height = *((css_fixed *)style->bytecode);
			advance_bytecode(style, sizeof(height));
			hu = *((uint32_t *)style->bytecode);
			advance_bytecode(style, sizeof(hu));
			break;
		case BACKGROUND_SIZE_COVER:
			type = CSS_BACKGROUND_SIZE_COVER;
			break;
		case BACKGROUND_SIZE_CONTAIN:
			type = CSS_BACKGROUND_SIZE_CONTAIN;
			break;
		}
	}
	if (css__outranks_existing(getOpcode(opv),
				   isImportant(opv),
				   state,
				   getFlagValue(opv))) {
		return set_background_size(state->computed,
					   type,
					   width,
					   css__to_css_unit(wu),
					   height,
					   css__to_css_unit(hu));
	}
	return CSS_OK;
}

css_error css__set_background_size_from_hint(const css_hint *hint,
					     css_computed_style *style)
{
	return set_background_size(style,
				   hint->status,
				   hint->data.position.h.value,
				   hint->data.position.h.unit,
				   hint->data.position.v.value,
				   hint->data.position.v.unit);
}

css_error css__initial_background_size(css_select_state *state)
{
	return set_background_size(state->computed,
				   CSS_BACKGROUND_SIZE_SET,
				   -1,
				   CSS_UNIT_PX,
				   -1,
				   CSS_UNIT_PX);
}

css_error css__copy_background_size(const css_computed_style *from,
				    css_computed_style *to)
{
	css_fixed width = -1, height = -1;
	css_unit wu = CSS_UNIT_PX, hu = CSS_UNIT_PX;
	uint8_t type = get_background_size(from, &width, &wu, &height, &hu);

	if (from == to)
		return CSS_OK;
	return set_background_size(to, type, width, wu, height, hu);
}

css_error css__compose_background_size(const css_computed_style *parent,
				       const css_computed_style *child,
				       css_computed_style *result)
{
	css_fixed width, height;
	css_unit wu, hu;
	uint8_t type = get_background_size(child, &width, &wu, &height, &hu);

	return css__copy_background_size(
		type == CSS_BACKGROUND_SIZE_INHERIT ? parent : child, result);
}
