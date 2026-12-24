#pragma once

#include "CambrianaBuild.h"

namespace Cambriana
{
	/**
	 * Converts closed form loaded from data saved before Surface. Only a closed form that is off was saved, as it differs from the
	 * default; it becomes Blocks, and the deprecated value returns to its default so it is converted once.
	 */
	inline void ConvertClosedForm(bool& bClosedFormDeprecated, ECambrianaSurface& Surface)
	{
		if (!bClosedFormDeprecated)
		{
			Surface = ECambrianaSurface::Blocks;
			bClosedFormDeprecated = true;
		}
	}
}
