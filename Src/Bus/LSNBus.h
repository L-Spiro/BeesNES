/**
 * Copyright L. Spiro 2021
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The glue between each component of the system. The bus allows components to talk to
 *	each other and keeps track of floating values for the emulation of an open bus.
 * All memory accesses that would go across a real NES bus go across this. This means components
 *	with internal RAM can still manage their own RAM internally however they please.
 *
 * We have to make this as fast as possible but there are a lot of quirks to accessing any given
 *	address, plus we want it to be extensible, able to handle the CPU bus and the PPU bus all in
 *	one class.  We can't afford a bunch of virtual function calls that could allow plug-&-play
 *	behavior where each component gets to customize its RAM access, and we also want to avoid too
 *	many branches, modulo operations (mirroring), and other heavy logic required to hardcode the
 *	whole system into a tangled mess.
 * We achieve per-address programmability with minimal branching and outer logic by storing an
 *	array of pointers to functions that each handle the access logic for that address.  One pointer
 *	per address.  The outer logic is branchless, simply calling the function associated with that
 *	address.  The functions themselves already know how to access the address to which they are
 *	assigned and can perform the minimal amount of processing necessary to access any specific
 *	address.  This means there will not be several if/else statements to check address ranges each
 *	time an example address is read or written plus modulo operations to handle mirroring, there
 *	will only be the minimal access code related to any specific address, whether that be mirroring
 *	or any other special-case operation for a given address.  This solves the performance issue
 *	along with the hard-to-follow logic issue.  During setup, the hardware components get to assign
 *	these accessors to addresses as they please, solving the extensibility/flexibility issues that
 *	would have been served by virtual functions.  Ultimately, memory access can be made into an
 *	entirely branchless system.
 *
 * An outward-facing design decision is to have the entire block of system RAM contiguous in memory
 *	here to make it easier to parse by external readers (IE an external debugger).
 *
 * Since the memory is contiguous and directly part of this class, allocating this on the stack
 *	may cause a stack overflow.
 */


#pragma once

#include "../LSNLSpiroNes.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>
#ifdef LSN_CPU_VERIFY
#include <vector>
#endif	// #ifdef LSN_CPU_VERIFY

namespace lsn {

	/**
	 * Class CBus
	 * \brief The glue between each component of the system.
	 *
	 * Description: The glue between each component of the system. The bus allows components to talk to
	 *	each other and keeps track of floating values for the emulation of an "open" bus.
	 * All memory accesses that would go across a real NES bus go across this. This means components
	 *	with internal RAM can still manage their own RAM internally however they please.
	 *
	 * We have to make this as fast as possible but there are a lot of quirks to accessing any given
	 *	address, plus we want it to be extensible, able to handle the CPU bus and the PPU bus all in
	 *	one class.  We can't afford a bunch of virtual function calls that could allow plug-&-play
	 *	behavior where each component gets to customize its RAM access, and we also want to avoid too
	 *	many branches, modulo operations (mirroring), and other heavy logic required to hardcode the
	 *	whole system into a tangled mess.
	 * We achieve per-address programmability with minimal branching and outer logic by storing an
	 *	array of pointers to functions that each handle the access logic for that address.  One pointer
	 *	per address.  The outer logic is branchless, simply calling the function associated with that
	 *	address.  The functions themselves already know how to access the address to which they are
	 *	assigned and can perform the minimal amount of processing necessary to access any specific
	 *	address.  This means there will not be several if/else statements to check address ranges each
	 *	time an example address is read or written plus modulo operations to handle mirroring, there
	 *	will only be the minimal access code related to any specific address, whether that be mirroring
	 *	or any other special-case operation for a given address.  This solves the performance issue
	 *	along with the hard-to-follow logic issue.  During setup, the hardware components get to assign
	 *	these accessors to addresses as they please, solving the extensibility/flexibility issues that
	 *	would have been served by virtual functions.  Ultimately, memory access can be made into an
	 *	entirely branchless system.
	 *
	 * An outward-facing design decision is to have the entire block of system RAM contiguous in memory
	 *	here to make it easier to parse by external readers (IE an external debugger).
	 *
	 * Since the memory is contiguous and directly part of this class, allocating this on the stack
	 *	may cause a stack overflow.
	 */
	template <unsigned _uSize>
	class CBus {
	public :
		// == Various constructors.
		CBus() :
			m_ui8LastRead( 0 ),
			m_ui8InternalBus( 0 ) {
		}
		~CBus() {
			ResetToKnown();
		}


		// == Types.
		/** An address-reading function. */
		typedef void (LSN_FASTCALL *		PfReadFunc)( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret );

		/** An address-writing function. */
		typedef void (LSN_FASTCALL *		PfWriteFunc)( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val );

		/** A function told about every address put on the bus (cartridges such as the MMC3 watch PPU A12). */
		typedef void (LSN_FASTCALL *		PfAddressWatchFunc)( void * _pvParm0, uint16_t _ui16Addr );

		/** An address accessor. */
		struct LSN_ADDR_ACCESSOR {
			PfReadFunc						pfReader;						/**< The function for reading the assigned address. */
			void *							pvReaderParm0;					/**< The reader's first parameter. */
			PfWriteFunc						pfWriter;						/**< The function for writing the assigned address. */
			void *							pvWriterParm0;					/**< The writer's first parameter. */
			uint16_t						ui16ReaderParm1;				/**< The reader's second parameter. */
			uint16_t						ui16WriterParm1;				/**< The writer's second parameter. */
		};

		/** A trampoline is a read/write function that has been inserted to perform its own operation at a given address and then optionally call the original read/write function for that address. */
		struct LSN_TRAMPOLINE {
			void *							pvReaderParm0;					/**< The trampoline reader's first parameter. */
			void *							pvWriterParm0;					/**< The trampoline writer's first parameter. */
			LSN_ADDR_ACCESSOR				aaOriginalFuncs;				/**< The original read/write functions and parameters so that the trampoline can call them if needed. */
		};


		// == Functions.
		/**
		 * Resets the bus to a known state.
		 */
		void								ResetToKnown() {
			ResetAnalog();
			std::memset( m_ui8Ram, 0, sizeof( m_ui8Ram ) );
			m_ui8LastRead = 0;
			m_ui8InternalBus = 0;
		}

		/**
		 * Performs an "analog" reset, allowing previous data to remain.
		 */
		void								ResetAnalog() {
			std::memset( m_ui8OpenBusMask, 0xFF, sizeof( m_ui8OpenBusMask ) );
		}

		/**
		 * Applies the default map to the memory.
		 */
		void								ApplyMap() {
			for ( auto I = Size(); I--; ) {
				SetReadFunc( uint16_t( I ), StdRead, nullptr, uint16_t( I ) );
				SetWriteFunc( uint16_t( I ), StdWrite, nullptr, uint16_t( I ) );
			}
			std::memset( m_ui8OpenBusMask, 0xFF, sizeof( m_ui8OpenBusMask ) );
			SetAddressWatcher( nullptr, nullptr );
#ifdef LSN_CPU_VERIFY
			m_vReadWriteLog.clear();
#endif	// #ifdef LSN_CPU_VERIFY
		}

		/**
		 * Sets the function told about every address put on the bus (see NotifyAddress()).  Only one watcher is kept.
		 *
		 * \param _pfFunc The function, or nullptr for none.
		 * \param _pvParm0 The first parameter passed to the function.
		 */
		void								SetAddressWatcher( PfAddressWatchFunc _pfFunc, void * _pvParm0 ) {
			m_pfAddressWatcher = _pfFunc;
			m_pvAddressWatcherParm0 = _pvParm0;
		}

		/**
		 * Tells the address watcher (if any) that an address has been put on the bus.  The owner of the bus (the PPU) calls this for every
		 *	address it drives:  each memory access, and its VRAM address (v) whenever v changes while it is not fetching for rendering.  Reads
		 *	and writes made through Read() and Write() do not call it, so debug inspection never disturbs the watcher.
		 *
		 * \param _ui16Addr The address on the bus.
		 */
		inline void							NotifyAddress( uint16_t _ui16Addr ) {
			if LSN_UNLIKELY( m_pfAddressWatcher ) { m_pfAddressWatcher( m_pvAddressWatcherParm0, _ui16Addr ); }
		}

		/**
		 * Performs a read of a given address.
		 *
		 * \param _ui16Addr The address to read.
		 * \return Returns the requested value.
		 */
		inline uint8_t						Read( uint16_t _ui16Addr ) {
			uint8_t ui8Ret = m_ui8LastRead;
			uint8_t ui8Mask;
			if constexpr ( _uSize == 0x10000 ) {
				const LSN_ADDR_ACCESSOR & aaAcc = m_aaAccessors[_ui16Addr];
				ui8Mask = m_ui8OpenBusMask[_ui16Addr];
				if LSN_UNLIKELY( !ui8Mask ) { ui8Ret = m_ui8InternalBus; }		// Registers inside the 2A03 never reach the external bus, so their open bits come from the internal one.
				aaAcc.pfReader( aaAcc.pvReaderParm0,
					aaAcc.ui16ReaderParm1,
					m_ui8Ram, ui8Ret );
			}
			else {
				uint16_t ui16Addr = _ui16Addr & (_uSize - 1);
				const LSN_ADDR_ACCESSOR & aaAcc = m_aaAccessors[ui16Addr];
				aaAcc.pfReader( aaAcc.pvReaderParm0,
					aaAcc.ui16ReaderParm1,
					m_ui8Ram, ui8Ret );
				ui8Mask = m_ui8OpenBusMask[ui16Addr];
			}
			m_ui8LastRead = (m_ui8LastRead & ~ui8Mask) | (ui8Ret & ui8Mask);
			m_ui8InternalBus = ui8Ret;

#ifdef LSN_CPU_VERIFY
			m_vReadWriteLog.push_back( { .ui16Address = _ui16Addr, .ui8Value = ui8Ret, .bRead = true } );
#endif	// #ifdef LSN_CPU_VERIFY
			return ui8Ret;
		}

		/**
		 * Performs a write of a given address.
		 *
		 * \param _ui16Addr The address to write.
		 * \param _ui8Val The value to write.
		 */
		inline void							Write( uint16_t _ui16Addr, uint8_t _ui8Val ) {
			//uint8_t ui8Mask;
			if constexpr ( _uSize == 0x10000 ) {
				const LSN_ADDR_ACCESSOR & aaAcc = m_aaAccessors[_ui16Addr];
				aaAcc.pfWriter( aaAcc.pvWriterParm0,
					aaAcc.ui16WriterParm1,
					m_ui8Ram, _ui8Val );
				//ui8Mask = m_ui8OpenBusMask[_ui16Addr];
			}
			else {
				uint16_t ui16Addr = _ui16Addr & (_uSize - 1);
				const LSN_ADDR_ACCESSOR & aaAcc = m_aaAccessors[ui16Addr];
				aaAcc.pfWriter( aaAcc.pvWriterParm0,
					aaAcc.ui16WriterParm1,
					m_ui8Ram, _ui8Val );
				//ui8Mask = m_ui8OpenBusMask[ui16Addr];
			}
			//m_ui8LastRead = (m_ui8LastRead & ~ui8Mask) | (_ui8Val & ui8Mask);
			m_ui8LastRead = _ui8Val;
			m_ui8InternalBus = _ui8Val;
#ifdef LSN_CPU_VERIFY
			m_vReadWriteLog.push_back( { .ui16Address = _ui16Addr, .ui8Value = _ui8Val, .bRead = false } );
#endif	// #ifdef LSN_CPU_VERIFY
		}

		/**
		 * Performs a debug read of a given address.  The address's debug accessor is used, which reads the same value as Read() without
		 *	side effects:  no registers are acknowledged or advanced, no mapper state changes, and the floating and internal busses are left
		 *	unchanged.  Trampolines (cheats, MMC2/MMC4 latches) are not applied to debug accessors.
		 *
		 * \param _ui16Addr The address to read.
		 * \return Returns the value at the address.
		 */
		inline uint8_t						DebugRead( uint16_t _ui16Addr ) {
			uint8_t ui8Ret = m_ui8LastRead;
			uint16_t ui16Addr = _ui16Addr & (_uSize - 1);
			if constexpr ( _uSize == 0x10000 ) {
				if LSN_UNLIKELY( !m_ui8OpenBusMask[ui16Addr] ) { ui8Ret = m_ui8InternalBus; }
			}
			const LSN_ADDR_ACCESSOR & aaAcc = m_aaDebugAccessors[ui16Addr];
			aaAcc.pfReader( aaAcc.pvReaderParm0,
				aaAcc.ui16ReaderParm1,
				m_ui8Ram, ui8Ret );
			return ui8Ret;
		}

		/**
		 * Performs a debug write of a given address.  The address's debug accessor is used, which performs the write's intended effect
		 *	without incidental side effects (for example, a debug write to $2007 stores to VRAM without advancing the VRAM address).  The
		 *	floating and internal busses are left unchanged.
		 *
		 * \param _ui16Addr The address to write.
		 * \param _ui8Val The value to write.
		 */
		inline void							DebugWrite( uint16_t _ui16Addr, uint8_t _ui8Val ) {
			const LSN_ADDR_ACCESSOR & aaAcc = m_aaDebugAccessors[_ui16Addr & (_uSize - 1)];
			aaAcc.pfWriter( aaAcc.pvWriterParm0,
				aaAcc.ui16WriterParm1,
				m_ui8Ram, _ui8Val );
		}

		/**
		 * Special-case function to set the floating value on the bus.  Only used by JAM instructions or in very rare specialized cases.
		 *
		 * \param _ui8Val The value to write.
		 */
		inline uint8_t						SetFloat( uint8_t _ui8Val ) {
			m_ui8LastRead = _ui8Val;
			return m_ui8LastRead;
		}

		/**
		 * Gets the floating value on the bus.
		 *
		 * \return Returns the floating value on the bus.
		 */
		inline uint8_t						GetFloat() const { return m_ui8LastRead; }

		/**
		 * Gets the CPU's internal data bus.  It matches the floating (external) bus except after reads of registers inside the 2A03 ($4015),
		 *	which drive only the internal bus.
		 *
		 * \return Returns the value on the internal data bus.
		 */
		inline uint8_t						GetInternal() const { return m_ui8InternalBus; }

		/**
		 * Sets the CPU's internal data bus.
		 *
		 * \param _ui8Val The value to put on the internal data bus.
		 */
		inline void							SetInternal( uint8_t _ui8Val ) { m_ui8InternalBus = _ui8Val; }

		/**
		 * Sets the floating-bus mask for an address.
		 * 
		 * \param _ui16Addr The address whose floating-bus mnask is to be updated.
		 * \param _ui8Mask The new floating-bus mask for the given address.
		 **/
		inline void							SetFloatMask( uint16_t _ui16Addr, uint8_t _ui8Mask ) {
			uint16_t ui16Addr = _ui16Addr & (_uSize - 1);
			m_ui8OpenBusMask[ui16Addr] = _ui8Mask;
		}

		/**
		 * Gets the size of the bus in bytes.
		 *
		 * \return Returns the size of the bus in bytes.
		 */
		inline constexpr uint32_t			Size() const { return _uSize; }

		/**
		 * Gets the read/write functions assigned to an address.
		 *
		 * \param _ui16Address The address whose functions to get.
		 * \return Returns the accessor for the address.
		 */
		inline const LSN_ADDR_ACCESSOR &	GetAccessor( uint16_t _ui16Address ) const { return m_aaAccessors[_ui16Address&(_uSize-1)]; }

		/**
		 * Gets the debug read/write functions assigned to an address.
		 *
		 * \param _ui16Address The address whose debug functions to get.
		 * \return Returns the debug accessor for the address.
		 */
		inline const LSN_ADDR_ACCESSOR &	GetDebugAccessor( uint16_t _ui16Address ) const { return m_aaDebugAccessors[_ui16Address&(_uSize-1)]; }

		/**
		 * Sets the read function for a given address.  The same function is also assigned as the address's debug read function; if the
		 *	function has side effects, follow this with SetDebugReadFunc() to assign a side-effect-free equivalent.
		 *
		 * \param _ui16Address The address to assign the read function.
		 * \param _pfReadFunc The function to assign to the address.
		 * \param _pvParm0 A data value assigned to the address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to the address.
		 */
		void								SetReadFunc( uint16_t _ui16Address, PfReadFunc _pfReadFunc, void * _pvParm0, uint16_t _ui16Parm1 ) {
			if ( _ui16Address < Size() ) {
				m_aaAccessors[_ui16Address].pfReader = _pfReadFunc;
				m_aaAccessors[_ui16Address].pvReaderParm0 = _pvParm0;
				m_aaAccessors[_ui16Address].ui16ReaderParm1 = _ui16Parm1;
				SetDebugReadFunc( _ui16Address, _pfReadFunc, _pvParm0, _ui16Parm1 );
			}
		}

		/**
		 * Sets the write function for a given address.  The same function is also assigned as the address's debug write function; if the
		 *	function has side effects, follow this with SetDebugWriteFunc() to assign a side-effect-free equivalent.
		 *
		 * \param _ui16Address The address to assign the write function.
		 * \param _pfWriteFunc The function to assign to the address.
		 * \param _pvParm0 A data value assigned to the address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to the address.
		 */
		void								SetWriteFunc( uint16_t _ui16Address, PfWriteFunc _pfWriteFunc, void * _pvParm0, uint16_t _ui16Parm1 ) {
			if ( _ui16Address < Size() ) {
				m_aaAccessors[_ui16Address].pfWriter = _pfWriteFunc;
				m_aaAccessors[_ui16Address].pvWriterParm0 = _pvParm0;
				m_aaAccessors[_ui16Address].ui16WriterParm1 = _ui16Parm1;
				SetDebugWriteFunc( _ui16Address, _pfWriteFunc, _pvParm0, _ui16Parm1 );
			}
		}

		/**
		 * Sets only the debug read function for a given address (see DebugRead()).  Call after SetReadFunc() when the read function has side
		 *	effects, passing a function that returns the same value without them.
		 *
		 * \param _ui16Address The address to assign the debug read function.
		 * \param _pfReadFunc The function to assign to the address.
		 * \param _pvParm0 A data value assigned to the address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to the address.
		 */
		void								SetDebugReadFunc( uint16_t _ui16Address, PfReadFunc _pfReadFunc, void * _pvParm0, uint16_t _ui16Parm1 ) {
			if ( _ui16Address < Size() ) {
				m_aaDebugAccessors[_ui16Address].pfReader = _pfReadFunc;
				m_aaDebugAccessors[_ui16Address].pvReaderParm0 = _pvParm0;
				m_aaDebugAccessors[_ui16Address].ui16ReaderParm1 = _ui16Parm1;
			}
		}

		/**
		 * Sets only the debug write function for a given address (see DebugWrite()).  Call after SetWriteFunc() when the write function has
		 *	incidental side effects, passing a function that performs the write without them.
		 *
		 * \param _ui16Address The address to assign the debug write function.
		 * \param _pfWriteFunc The function to assign to the address.
		 * \param _pvParm0 A data value assigned to the address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to the address.
		 */
		void								SetDebugWriteFunc( uint16_t _ui16Address, PfWriteFunc _pfWriteFunc, void * _pvParm0, uint16_t _ui16Parm1 ) {
			if ( _ui16Address < Size() ) {
				m_aaDebugAccessors[_ui16Address].pfWriter = _pfWriteFunc;
				m_aaDebugAccessors[_ui16Address].pvWriterParm0 = _pvParm0;
				m_aaDebugAccessors[_ui16Address].ui16WriterParm1 = _ui16Parm1;
			}
		}

		/**
		 * Inserts a read trampoline function for a given address.  The debug read function is not changed.  The read function's _pvParm0 value will be a pointer to the trampoline.  reinterpret_cast<LSN_TRAMPOLINE *>(_pvParm0)->pvReaderParm0 holds the "_pvParm0" value passed here.
		 *
		 * \param _ui16Address The address to assign the read function.
		 * \param _pfReadFunc The function to assign to the address.
		 * \param _pvParm0 A data value assigned to the address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to the address.
		 * \param _ptTrampoline A pointer to receive the trampoline's "original" data.
		 */
		void								SetTrampolineReadFunc( uint16_t _ui16Address, PfReadFunc _pfReadFunc, void * _pvParm0, uint16_t _ui16Parm1, LSN_TRAMPOLINE * _ptTrampoline ) {
			if ( _ui16Address < Size() && _ptTrampoline ) {
				_ptTrampoline->pvReaderParm0 = _pvParm0;
				_ptTrampoline->aaOriginalFuncs.pfReader = m_aaAccessors[_ui16Address].pfReader;
				_ptTrampoline->aaOriginalFuncs.pvReaderParm0 = m_aaAccessors[_ui16Address].pvReaderParm0;
				_ptTrampoline->aaOriginalFuncs.ui16ReaderParm1 = m_aaAccessors[_ui16Address].ui16ReaderParm1;
				m_aaAccessors[_ui16Address].pfReader = _pfReadFunc;
				m_aaAccessors[_ui16Address].pvReaderParm0 = _ptTrampoline;
				m_aaAccessors[_ui16Address].ui16ReaderParm1 = _ui16Parm1;
			}
		}

		/**
		 * Inserts a write trampoline function for a given address.  The debug write function is not changed.  The write function's _pvParm0 value will be a pointer to the trampoline.  reinterpret_cast<LSN_TRAMPOLINE *>(_pvParm0)->pvWriterParm0 holds the "_pvParm0" value passed here.
		 *
		 * \param _ui16Address The address to assign the write function.
		 * \param _pfWriteFunc The function to assign to the address.
		 * \param _pvParm0 A data value assigned to the address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to the address.
		 * \param _ptTrampoline A pointer to receive the trampoline's "original" data.
		 */
		void								SetTrampolineWriteFunc( uint16_t _ui16Address, PfWriteFunc _pfWriteFunc, void * _pvParm0, uint16_t _ui16Parm1, LSN_TRAMPOLINE * _ptTrampoline ) {
			if ( _ui16Address < Size() && _ptTrampoline ) {
				_ptTrampoline->pvWriterParm0 = _pvParm0;
				_ptTrampoline->aaOriginalFuncs.pfWriter = m_aaAccessors[_ui16Address].pfWriter;
				_ptTrampoline->aaOriginalFuncs.pvWriterParm0 = m_aaAccessors[_ui16Address].pvWriterParm0;
				_ptTrampoline->aaOriginalFuncs.ui16WriterParm1 = m_aaAccessors[_ui16Address].ui16WriterParm1;
				m_aaAccessors[_ui16Address].pfWriter = _pfWriteFunc;
				m_aaAccessors[_ui16Address].pvWriterParm0 = _ptTrampoline;
				m_aaAccessors[_ui16Address].ui16WriterParm1 = _ui16Parm1;
			}
		}

		/**
		 * Removes a read trampoline inserted by SetTrampolineReadFunc(), restoring the read function, parameter, and 16-bit parameter that it
		 *	replaced.  Only the outermost trampoline at an address can be removed (the one inserted last), so remove trampolines in the reverse
		 *	order of insertion.  If the address no longer uses the trampoline (for example ApplyMap() has replaced it), nothing is changed.
		 *
		 * \param _ui16Address The address from which to remove the trampoline.
		 * \param _ptTrampoline The trampoline that was passed to SetTrampolineReadFunc().
		 * \return Returns true if the trampoline was the address's read function and was removed.
		 */
		bool								RemoveTrampolineReadFunc( uint16_t _ui16Address, const LSN_TRAMPOLINE * _ptTrampoline ) {
			if LSN_UNLIKELY( _ui16Address >= Size() || !_ptTrampoline ) { return false; }
			LSN_ADDR_ACCESSOR & aaAcc = m_aaAccessors[_ui16Address];
			if LSN_UNLIKELY( aaAcc.pvReaderParm0 != _ptTrampoline ) { return false; }
			aaAcc.pfReader = _ptTrampoline->aaOriginalFuncs.pfReader;
			aaAcc.pvReaderParm0 = _ptTrampoline->aaOriginalFuncs.pvReaderParm0;
			aaAcc.ui16ReaderParm1 = _ptTrampoline->aaOriginalFuncs.ui16ReaderParm1;
			return true;
		}

		/**
		 * Removes a write trampoline inserted by SetTrampolineWriteFunc(), restoring the write function, parameter, and 16-bit parameter that
		 *	it replaced.  Only the outermost trampoline at an address can be removed (the one inserted last), so remove trampolines in the
		 *	reverse order of insertion.  If the address no longer uses the trampoline (for example ApplyMap() has replaced it), nothing is
		 *	changed.
		 *
		 * \param _ui16Address The address from which to remove the trampoline.
		 * \param _ptTrampoline The trampoline that was passed to SetTrampolineWriteFunc().
		 * \return Returns true if the trampoline was the address's write function and was removed.
		 */
		bool								RemoveTrampolineWriteFunc( uint16_t _ui16Address, const LSN_TRAMPOLINE * _ptTrampoline ) {
			if LSN_UNLIKELY( _ui16Address >= Size() || !_ptTrampoline ) { return false; }
			LSN_ADDR_ACCESSOR & aaAcc = m_aaAccessors[_ui16Address];
			if LSN_UNLIKELY( aaAcc.pvWriterParm0 != _ptTrampoline ) { return false; }
			aaAcc.pfWriter = _ptTrampoline->aaOriginalFuncs.pfWriter;
			aaAcc.pvWriterParm0 = _ptTrampoline->aaOriginalFuncs.pvWriterParm0;
			aaAcc.ui16WriterParm1 = _ptTrampoline->aaOriginalFuncs.ui16WriterParm1;
			return true;
		}

		/**
		 * Copy data to the bus.
		 *
		 * \param _pui8Data The data to copy.
		 * \param _ui32Size The size of the data to which _pui8Data points.
		 * \param _ui16Address The address to which to copy the data.
		 */
		inline void							CopyToMemory( const uint8_t * _pui8Data, uint32_t _ui32Size, uint16_t _ui16Address ) {
			if ( _ui16Address < Size() ) {
				size_t stEnd = _ui32Size + size_t( _ui16Address );
				if ( stEnd > Size() ) { stEnd = Size(); }
				std::memcpy( &m_ui8Ram[_ui16Address], _pui8Data, stEnd - _ui16Address );
			}
		}

		/**
		 * Inspect a RAM location for debug purposes.
		 *
		 * \param _ui16Address The address to read.
		 * \return Returns the value at the given address, bypassing normal bus access routines.
		 */
		inline uint8_t						DBG_Inspect( uint16_t _ui16Address ) {
			return m_ui8Ram[_ui16Address];
		}

		/**
		 * Writes a single value to a RAM location for debug purposes.
		 * 
		 * \param _u16Address The address to which to write.
		 * \param _ui8Val The value to write to the given addres.
		 **/
		inline void							DBG_Write( uint16_t _ui16Address, uint8_t _ui8Val ) {
			m_ui8Ram[_ui16Address] = _ui8Val;
		}

		/**
		 * Fills the memory with a value.
		 *
		 * \param _ui8Val the value with which to fill the memory.
		 */
		void								DGB_FillMemory( uint8_t _ui8Val ) {
			for ( auto I = _uSize; I--; ) {
				m_ui8Ram[I] = _ui8Val;
			}
		}

		/**
		 * Fills the memory with a 4-byte value.
		 *
		 * \param _ui32Val the value with which to fill the memory.
		 */
		void								DGB_FillMemoryUi32( uint32_t _ui32Val ) {
			uint32_t * pui32This = reinterpret_cast<uint32_t *>(m_ui8Ram);
			for ( auto I = _uSize / sizeof( uint32_t ); I--; ) {
				pui32This[I] = _ui32Val;
			}
		}

		/**
		 * Randomizes the entire block of memory.
		 **/
		void								DGB_Randomize() {
			std::random_device rdDev;
			std::mt19937 mGen( rdDev() );
			std::normal_distribution<double> urdDist( 128.0, 20.0 );

			for ( auto I = _uSize; I--; ) {
				m_ui8Ram[I] = static_cast<uint8_t>(std::round( std::clamp( urdDist( mGen ), 0.0, 255.0 ) ));
			}
		}

		/**
		 * A standard read function.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL			StdRead( void * /*_pvParm0*/, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			_ui8Ret = _pui8Data[_ui16Parm1];
		}

		/**
		 * A standard write function.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL			StdWrite( void * /*_pvParm0*/, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			_pui8Data[_ui16Parm1] = _ui8Val;
		}

		/**
		 * A function usable for addresses that can't be read.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL			NoRead( void * /*_pvParm0*/, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &/*_ui8Ret*/ ) {
		}

		/**
		 * A function usable for addresses that can't be written.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL			NoWrite( void * /*_pvParm0*/, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t /*_ui8Val*/ ) {
		}


#ifdef LSN_CPU_VERIFY
		// == Types.
		struct LSN_READ_WRITE_LOG {
			uint16_t						ui16Address;
			uint8_t							ui8Value;
			bool							bRead;
		};


		// == Functions.
		/**
		 * Gets the read/write log.
		 *
		 * \return Returns a constant reference to the read/write log.
		 */
		std::vector<LSN_READ_WRITE_LOG> &	ReadWriteLog() { return m_vReadWriteLog; }
#endif	// #ifdef LSN_CPU_VERIFY



	protected :
		// == Members.
		LSN_ALIGN( 0x100 )
		uint8_t								m_ui8OpenBusMask[_uSize];		/**< The open-bus update mask.  Usually 0xFF to update all bits, but $4015 is set to 0x00 to update no floating-bus bits (its open bits come from the internal bus instead). */
		uint8_t								m_ui8Ram[_uSize];				/**< Memory of _uSize bytes. */
		LSN_ADDR_ACCESSOR					m_aaAccessors[_uSize];			/**< Access functions. */
		LSN_ADDR_ACCESSOR					m_aaDebugAccessors[_uSize];		/**< Side-effect-free access functions (see DebugRead() and DebugWrite()). */
		PfAddressWatchFunc					m_pfAddressWatcher = nullptr;	/**< Told about every address put on the bus (see NotifyAddress()). */
		void *								m_pvAddressWatcherParm0 = nullptr;	/**< The address watcher's first parameter. */
		uint8_t								m_ui8LastRead;					/**< The floating value. */
		uint8_t								m_ui8InternalBus;				/**< The CPU's internal data bus. */


#ifdef LSN_CPU_VERIFY
		// == Members.
		std::vector<LSN_READ_WRITE_LOG>		m_vReadWriteLog;
#endif	// #ifdef LSN_CPU_VERIFY
	};


	// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
	// DEFINITIONS
	// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
	// == Types.
	/** The system-wide CPU bus. */
	typedef CBus<LSN_MEM_FULL_SIZE>			CCpuBus;

	/** The PPU bus. */
	typedef CBus<LSN_PPU_MEM_FULL_SIZE>		CPpuBus;

}	// namespace lsn
