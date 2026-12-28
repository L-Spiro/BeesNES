/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 192 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper192
	 * \brief Mapper 192 implementation.
	 *
	 * Description: Mapper 192 implementation.
	 */
	class CMapper192 : public CMapper004Multicart {
	public :
		CMapper192() {}
		virtual ~CMapper192() {}


	protected :
		// == Functions.
		/**
		 * Determines whether a CHR bank is mapped to CHR RAM (MMC3 CHR banks $08-$0B).
		 *
		 * \param _ui32Bank The MMC3 CHR bank.
		 * \return Returns true if the bank is CHR RAM.
		 */
		static inline bool								IsRamBank( uint32_t _ui32Bank ) {
			return _ui32Bank >= 0x08 && _ui32Bank <= 0x0B;
		}

		/**
		 * Determines whether a PPU window is mapped to CHR RAM.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns true if the window is CHR RAM.
		 */
		virtual bool									ChrIsRam( unsigned _uSlot ) const override {
			return CMapper004Multicart::ChrIsRam( _uSlot ) || IsRamBank( Mmc3ChrBank( _uSlot ) );
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window:  the MMC3 bank for CHR ROM, or the bank's index within the 4 KiB of
		 *	CHR RAM.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			const uint32_t ui32Bank = Mmc3ChrBank( _uSlot );
			if ( m_prRom->vChrRom.size() && IsRamBank( ui32Bank ) ) { return ui32Bank - 0x08; }
			return ui32Bank;
		}
	};

}	// namespace lsn
