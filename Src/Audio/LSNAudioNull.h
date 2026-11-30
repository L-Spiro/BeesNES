/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: An audio device that outputs nothing (for platforms without an audio back end yet, or builds with LSN_NULL_AUDIO).
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNAudioBase.h"

namespace lsn {

	/**
	 * Class CAudioNull
	 * \brief An audio device that outputs nothing.
	 *
	 * Description: An audio device that outputs nothing.  CAudioBase's defaults accept and discard everything else.
	 */
	class CAudioNull : public CAudioBase {
	public :
		// == Functions.
		/**
		 * Discards a sample.
		 *
		 * \param _fSample The sample to discard.
		 */
		virtual void										AddSample( float /*_fSample*/ ) override {}
	};

}	// namespace lsn
