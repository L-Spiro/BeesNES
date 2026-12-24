/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The serial EEPROMs used by the Bandai FCG boards (X24C01 and 24C02).
 */


#pragma once

#include <cstdint>
#include <vector>


namespace lsn {

	/**
	 * Class CI2cEeprom24C0X
	 * \brief The interface shared by the bit-banged serial EEPROMs.
	 *
	 * Description: The interface shared by the bit-banged serial EEPROMs.  The host drives SCL and SDA with Write() and reads the
	 *	EEPROM's SDA output with Read().
	 */
	class CI2cEeprom24C0X {
	public :
		CI2cEeprom24C0X( size_t _sSize ) :
			m_vData( _sSize, 0xFF ) {
		}
		virtual ~CI2cEeprom24C0X() {
		}


		// == Functions.
		/**
		 * Sets the levels of the SCL and SDA lines.
		 *
		 * \param _bScl The SCL level.
		 * \param _bSda The SDA level.
		 */
		virtual void									Write( bool _bScl, bool _bSda ) = 0;

		/**
		 * Gets the level the EEPROM drives on SDA.
		 *
		 * \return Returns 1 if the EEPROM releases SDA (high) or 0 if it pulls SDA low.
		 */
		inline uint8_t									Read() const { return m_ui8Output; }

		/**
		 * Gets the EEPROM contents.
		 *
		 * \return Returns a reference to the EEPROM contents.
		 */
		inline std::vector<uint8_t> &					Data() { return m_vData; }

		/**
		 * Determines whether the EEPROM contents have been written since the last call to ClearDirty().
		 *
		 * \return Returns true if any byte has been written.
		 */
		inline bool										Dirty() const { return m_bDirty; }

		/**
		 * Clears the dirty flag.
		 */
		inline void										ClearDirty() { m_bDirty = false; }


	protected :
		// == Enumerations.
		/** The transfer modes. */
		enum LSN_MODE : uint8_t {
			LSN_M_IDLE,																/**< Waiting for a start condition. */
			LSN_M_CHIP_ADDRESS,														/**< Receiving the device-select byte (24C02). */
			LSN_M_ADDRESS,															/**< Receiving the word address. */
			LSN_M_READ,																/**< Sending a data byte. */
			LSN_M_WRITE,															/**< Receiving a data byte. */
			LSN_M_SEND_ACK,															/**< Sending an acknowledge. */
			LSN_M_WAIT_ACK,															/**< Waiting for the host's acknowledge. */
		};


		// == Members.
		std::vector<uint8_t>							m_vData;					/**< The EEPROM contents. */
		LSN_MODE										m_mMode = LSN_M_IDLE;		/**< The current mode. */
		LSN_MODE										m_mNextMode = LSN_M_IDLE;	/**< The mode to enter after an acknowledge. */
		uint8_t											m_ui8Address = 0;			/**< The word address. */
		uint8_t											m_ui8ChipAddress = 0;		/**< The device-select byte. */
		uint8_t											m_ui8Data = 0;				/**< The byte being sent or received. */
		uint8_t											m_ui8Counter = 0;			/**< The bit counter. */
		uint8_t											m_ui8Output = 1;			/**< The SDA output. */
		bool											m_bPrevScl = false;			/**< The previous SCL level. */
		bool											m_bPrevSda = false;			/**< The previous SDA level. */
		bool											m_bDirty = false;			/**< Set when a byte is written. */


		// == Functions.
		/**
		 * Determines whether the new levels form a start condition (SDA falls while SCL stays high).
		 *
		 * \param _bScl The SCL level.
		 * \param _bSda The SDA level.
		 * \return Returns true for a start condition.
		 */
		inline bool										IsStart( bool _bScl, bool _bSda ) const { return m_bPrevScl && _bScl && m_bPrevSda && !_bSda; }

		/**
		 * Determines whether the new levels form a stop condition (SDA rises while SCL stays high).
		 *
		 * \param _bScl The SCL level.
		 * \param _bSda The SDA level.
		 * \return Returns true for a stop condition.
		 */
		inline bool										IsStop( bool _bScl, bool _bSda ) const { return m_bPrevScl && _bScl && !m_bPrevSda && _bSda; }

		/**
		 * Stores a received byte.
		 */
		inline void										Store() {
			m_vData[m_ui8Address % m_vData.size()] = m_ui8Data;
			m_bDirty = true;
		}

		/**
		 * Loads the byte at the current address for sending.
		 */
		inline void										Load() {
			m_ui8Data = m_vData[m_ui8Address % m_vData.size()];
		}
	};


	/**
	 * Class CI2cEeprom24C01
	 * \brief The Xicor X24C01 128-byte serial EEPROM.
	 *
	 * Description: The Xicor X24C01 128-byte serial EEPROM.  There is no device-select byte: the start condition is followed by the
	 *	7-bit word address and the read/write bit.  Addresses and data are clocked LSB first.
	 */
	class CI2cEeprom24C01 : public CI2cEeprom24C0X {
	public :
		CI2cEeprom24C01() :
			CI2cEeprom24C0X( 128 ) {
		}


		// == Functions.
		/**
		 * Sets the levels of the SCL and SDA lines.
		 *
		 * \param _bScl The SCL level.
		 * \param _bSda The SDA level.
		 */
		virtual void									Write( bool _bScl, bool _bSda ) {
			if ( IsStart( _bScl, _bSda ) ) {
				m_mMode = LSN_M_ADDRESS;
				m_ui8Address = 0;
				m_ui8Counter = 0;
				m_ui8Output = 1;
			}
			else if ( IsStop( _bScl, _bSda ) ) {
				m_mMode = LSN_M_IDLE;
				m_ui8Output = 1;
			}
			else if ( !m_bPrevScl && _bScl ) {
				switch ( m_mMode ) {
					case LSN_M_ADDRESS : {
						if ( m_ui8Counter < 7 ) {
							m_ui8Address = uint8_t( (m_ui8Address & ~(1 << m_ui8Counter)) | (uint8_t( _bSda ) << m_ui8Counter) );
							++m_ui8Counter;
						}
						else if ( m_ui8Counter == 7 ) {
							m_ui8Counter = 8;
							if ( _bSda ) {
								m_mNextMode = LSN_M_READ;
								Load();
							}
							else {
								m_mNextMode = LSN_M_WRITE;
							}
						}
						break;
					}
					case LSN_M_SEND_ACK : {
						m_ui8Output = 0;
						break;
					}
					case LSN_M_READ : {
						if ( m_ui8Counter < 8 ) {
							m_ui8Output = (m_ui8Data >> m_ui8Counter) & 1;
							++m_ui8Counter;
						}
						break;
					}
					case LSN_M_WRITE : {
						if ( m_ui8Counter < 8 ) {
							m_ui8Data = uint8_t( (m_ui8Data & ~(1 << m_ui8Counter)) | (uint8_t( _bSda ) << m_ui8Counter) );
							++m_ui8Counter;
						}
						break;
					}
					case LSN_M_WAIT_ACK : {
						if ( !_bSda ) {
							m_mNextMode = LSN_M_READ;
							Load();
						}
						else {
							m_mNextMode = LSN_M_IDLE;
						}
						break;
					}
					default : {}
				}
			}
			else if ( m_bPrevScl && !_bScl ) {
				switch ( m_mMode ) {
					case LSN_M_ADDRESS : {
						if ( m_ui8Counter == 8 ) {
							m_mMode = LSN_M_SEND_ACK;
							m_ui8Output = 1;
						}
						break;
					}
					case LSN_M_SEND_ACK : {}
					case LSN_M_WAIT_ACK : {
						m_mMode = m_mNextMode;
						m_ui8Counter = 0;
						m_ui8Output = 1;
						break;
					}
					case LSN_M_READ : {
						if ( m_ui8Counter == 8 ) {
							m_mMode = LSN_M_WAIT_ACK;
							m_ui8Output = 1;
							m_ui8Address = (m_ui8Address + 1) & 0x7F;
						}
						break;
					}
					case LSN_M_WRITE : {
						if ( m_ui8Counter == 8 ) {
							Store();
							m_mMode = LSN_M_SEND_ACK;
							m_mNextMode = LSN_M_WRITE;
							m_ui8Address = (m_ui8Address + 1) & 0x7F;
						}
						break;
					}
					default : {}
				}
			}
			m_bPrevScl = _bScl;
			m_bPrevSda = _bSda;
		}
	};


	/**
	 * Class CI2cEeprom24C02
	 * \brief The 24C02 256-byte I2C EEPROM.
	 *
	 * Description: The 24C02 256-byte I2C EEPROM.  The start condition is followed by the device-select byte (1010xxxR), then for
	 *	writes the word address and the data.  Bytes are clocked MSB first.
	 */
	class CI2cEeprom24C02 : public CI2cEeprom24C0X {
	public :
		CI2cEeprom24C02() :
			CI2cEeprom24C0X( 256 ) {
		}


		// == Functions.
		/**
		 * Sets the levels of the SCL and SDA lines.
		 *
		 * \param _bScl The SCL level.
		 * \param _bSda The SDA level.
		 */
		virtual void									Write( bool _bScl, bool _bSda ) {
			if ( IsStart( _bScl, _bSda ) ) {
				m_mMode = LSN_M_CHIP_ADDRESS;
				m_ui8Counter = 0;
				m_ui8Output = 1;
			}
			else if ( IsStop( _bScl, _bSda ) ) {
				m_mMode = LSN_M_IDLE;
				m_ui8Output = 1;
			}
			else if ( !m_bPrevScl && _bScl ) {
				switch ( m_mMode ) {
					case LSN_M_CHIP_ADDRESS : {
						ShiftIn( m_ui8ChipAddress, _bSda );
						break;
					}
					case LSN_M_ADDRESS : {
						ShiftIn( m_ui8Address, _bSda );
						break;
					}
					case LSN_M_READ : {
						if ( m_ui8Counter < 8 ) {
							m_ui8Output = (m_ui8Data >> (7 - m_ui8Counter)) & 1;
							++m_ui8Counter;
						}
						break;
					}
					case LSN_M_WRITE : {
						ShiftIn( m_ui8Data, _bSda );
						break;
					}
					case LSN_M_SEND_ACK : {
						m_ui8Output = 0;
						break;
					}
					case LSN_M_WAIT_ACK : {
						if ( !_bSda ) {
							m_mNextMode = LSN_M_READ;
							Load();
						}
						else {
							m_mNextMode = LSN_M_IDLE;
						}
						break;
					}
					default : {}
				}
			}
			else if ( m_bPrevScl && !_bScl ) {
				switch ( m_mMode ) {
					case LSN_M_CHIP_ADDRESS : {
						if ( m_ui8Counter == 8 ) {
							m_ui8Counter = 0;
							m_ui8Output = 1;
							if ( (m_ui8ChipAddress & 0xF0) == 0xA0 ) {
								m_mMode = LSN_M_SEND_ACK;
								if ( m_ui8ChipAddress & 0x01 ) {
									m_mNextMode = LSN_M_READ;
									Load();
								}
								else {
									m_mNextMode = LSN_M_ADDRESS;
								}
							}
							else {
								m_mMode = LSN_M_IDLE;
							}
						}
						break;
					}
					case LSN_M_ADDRESS : {
						if ( m_ui8Counter == 8 ) {
							m_ui8Counter = 0;
							m_ui8Output = 1;
							m_mMode = LSN_M_SEND_ACK;
							m_mNextMode = LSN_M_WRITE;
						}
						break;
					}
					case LSN_M_READ : {
						if ( m_ui8Counter == 8 ) {
							m_mMode = LSN_M_WAIT_ACK;
							m_ui8Output = 1;
							m_ui8Address = uint8_t( m_ui8Address + 1 );
						}
						break;
					}
					case LSN_M_WRITE : {
						if ( m_ui8Counter == 8 ) {
							Store();
							m_ui8Counter = 0;
							m_mMode = LSN_M_SEND_ACK;
							m_mNextMode = LSN_M_WRITE;
							m_ui8Address = uint8_t( m_ui8Address + 1 );
						}
						break;
					}
					case LSN_M_SEND_ACK : {}
					case LSN_M_WAIT_ACK : {
						m_mMode = m_mNextMode;
						m_ui8Counter = 0;
						m_ui8Output = 1;
						break;
					}
					default : {}
				}
			}
			m_bPrevScl = _bScl;
			m_bPrevSda = _bSda;
		}


	protected :
		// == Functions.
		/**
		 * Shifts a bit into a byte, MSB first.
		 *
		 * \param _ui8Dst The byte receiving the bit.
		 * \param _bBit The bit.
		 */
		inline void										ShiftIn( uint8_t &_ui8Dst, bool _bBit ) {
			if ( m_ui8Counter < 8 ) {
				_ui8Dst = uint8_t( (_ui8Dst & ~(0x80 >> m_ui8Counter)) | (uint8_t( _bBit ) << (7 - m_ui8Counter)) );
				++m_ui8Counter;
			}
		}
	};

}	// namespace lsn
