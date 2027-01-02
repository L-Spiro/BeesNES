/**
 * Copyright L. Spiro 2024
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Enough emulation of a Ricoh 6502 CPU to run a Nintendo Entertainment System.
 * 
 * https://www.nesdev.org/6502_cpu.txt
 * http://www.oxyron.de/html/opcodes02.html
 * http://www.6502.org/tutorials/6502opcodes.html
 * http://users.telenet.be/kim1-6502/6502/proman.html
 * http://problemkaputt.de/everynes.htm#cpu65xxmicroprocessor
 * https://www.masswerk.at/6502/6502_instruction_set.html
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "../Bus/LSNBus.h"
#include "../Input/LSNInputPoller.h"
#include "../Mappers/LSNMapperBase.h"
#include "../System/LSNSystemBase.h"
#include "../System/LSNTickable.h"
#include "LSNCpuBase.h"

#include <vector>

#ifdef LSN_CPU_VERIFY
#include "LSONJson.h"
#endif	// #ifdef LSN_CPU_VERIFY


#define LSN_INSTR_START_PHI1( ISREAD )						if constexpr ( ISREAD ) { if LSN_UNLIKELY( _pcCpu->m_bRdyLow || _pcCpu->m_bDmcDma || _pcCpu->m_bDmaHaltReadDone ) { _pcCpu->DmaReadCycleCheck(); } } else { if LSN_UNLIKELY( _pcCpu->m_bDmaHaltReadDone ) { _pcCpu->DmaWriteCycle(); } } if LSN_LIKELY( !_pcCpu->m_bRdyLow ) { ++_pcCpu->m_ui8RdyOffCnt; }
#define LSN_INSTR_END_PHI1									
#define LSN_INSTR_START_PHI2_READ( ADDR, RESULT )			if LSN_UNLIKELY( _pcCpu->m_fsStateBackup.bCopiedState ) { _pcCpu->m_ui16DmaCpuAddress = uint16_t( ADDR );								\
																if LSN_LIKELY( !_pcCpu->m_bDmaKeepsHaltRead || _pcCpu->m_bDmaHaltReadDone ) {														\
																	_pcCpu->RestoreState();																									\
																	_pcCpu->DmaCycle();																										\
																	_pcCpu->m_pfTickFunc = &CCpu6502::Tick_Dma<false>;																		\
																	return; }																												\
																_pcCpu->m_fsStateBackup.bCopiedState = false;																			\
																_pcCpu->m_bDmaHaltReadDone = true;																							\
																_pcCpu->DmaCycle<false>(); }																									\
															RESULT = _pcCpu->m_pbBus->Read( uint16_t( ADDR ) )
#define LSN_INSTR_START_PHI2_WRITE( ADDR, VAL )				_pcCpu->m_pbBus->Write( uint16_t( ADDR ), uint8_t( VAL ) )
#define LSN_INSTR_END_PHI2									//if LSN_LIKELY( !_pcCpu->m_bRdyLow ) { ++_pcCpu->m_ui8RdyOffCnt; }

#define LSN_NEXT_FUNCTION_BY( AMT )							_pcCpu->m_fsState.ui8FuncIndex += uint8_t( AMT )
#define LSN_NEXT_FUNCTION									LSN_NEXT_FUNCTION_BY( 1 )
#define LSN_FINISH_INST( CHECK_INTERRUPTS )					if constexpr ( CHECK_INTERRUPTS ) { LSN_CHECK_INTERRUPTS; } LSN_NEXT_FUNCTION

//#define LSN_CHECK_INTERRUPTS								if ( !(_pcCpu->m_fsState.rRegs.ui8Status & I()) ) { _pcCpu->m_bHandleIrq = _pcCpu->m_bIrqStatusPhi1Flag; } _pcCpu->m_bHandleNmi |= _pcCpu->m_bNmiStatusPhi1Flag
#define LSN_CHECK_INTERRUPTS								if ( !(_pcCpu->m_fsState.rRegs.ui8Status & I()) ) { _pcCpu->m_bHandleIrq = _pcCpu->m_bIrqStatusPhi1Flag; } _pcCpu->m_bHandleNmi |= _pcCpu->m_bDetectedNmi

#define LSN_PUSH( VAL )										LSN_INSTR_START_PHI2_WRITE( (0x100 | uint8_t( _pcCpu->m_fsState.rRegs.ui8S + _i8SOff )), (VAL) ); _pcCpu->m_fsState.ui8SModify = uint8_t( -1L + _i8SOff )
#define LSN_POP( RESULT )									LSN_INSTR_START_PHI2_READ( (0x100 | uint8_t( _pcCpu->m_fsState.rRegs.ui8S + _i8SOff )), (RESULT) ); _pcCpu->m_fsState.ui8SModify = uint8_t( 1 + _i8SOff )

#define LSN_UPDATE_PC										if LSN_LIKELY( _pcCpu->m_fsState.bAllowWritingToPc ) { _pcCpu->m_fsState.rRegs.ui16Pc += _pcCpu->m_fsState.ui16PcModify; } _pcCpu->m_fsState.ui16PcModify = 0
#define LSN_UPDATE_S										_pcCpu->m_fsState.rRegs.ui8S += _pcCpu->m_fsState.ui8SModify; _pcCpu->m_fsState.ui8SModify = 0

#define LSN_R												true
#define LSN_W												false

#define LSN_TO_A											true
#define LSN_TO_P											false
#define LSN_FROM_A											true
#define LSN_FROM_P											false

#ifdef LSN_CPU_VERIFY
//#define LSN_CYCLES_DOC										1
#endif	// #ifdef LSN_CPU_VERIFY
#ifdef LSN_CYCLES_DOC
#define LSN_PRINT_STACK																																			\
	if ( int8_t( _pcCpu->m_fsState.ui8SModify ) < 0 ) { lsn::DebugA( ("Dec. S by " + std::to_string( -int8_t( _pcCpu->m_fsState.ui8SModify ) ) + ". ").c_str() ); }				\
	else if ( int8_t( _pcCpu->m_fsState.ui8SModify ) > 0 ) { lsn::DebugA( ("Inc. S by " + std::to_string( int8_t( _pcCpu->m_fsState.ui8SModify ) ) + ". ").c_str() ); }
#define LSN_PRINT_PC																																			\
	if ( int16_t( _pcCpu->m_fsState.ui16PcModify ) < 0 ) { lsn::DebugA( "Dec. PC. " ); }																				\
	else if ( int16_t( _pcCpu->m_fsState.ui16PcModify ) > 0 ) { lsn::DebugA( "Inc. PC. " ); }
#else
#define LSN_PRINT_STACK
#define LSN_PRINT_PC
#endif	// #ifdef LSN_CYCLES_DOC


namespace lsn {

#pragma warning( push )
#pragma warning( disable : 4324 )	// warning C4324: 'lsn::CCpu6502::LSN_FULL_STATE': structure was padded due to alignment specifier

	/**
	 * Class CCpu6502
	 * \brief Enough emulation of a Ricoh 6502 CPU to run a Nintendo Entertainment System.
	 *
	 * Description: Enough emulation of a Ricoh 6502 CPU to run a Nintendo Entertainment System.
	 */
	class CCpu6502 : public CTickable, public CCpuBase {
	public :
		// == Various constructors.
		CCpu6502( CCpuBus * _pbBus, CSystemBase * _psbSystem );
		~CCpu6502();


		// == Enumeration.
		/** Status flags. */
		static constexpr uint8_t							C() { return (1 << 0); }														/**< Carry         (0=No Carry, 1=Carry). */
		static constexpr uint8_t							Z() { return (1 << 1); }														/**< Zero          (0=Nonzero, 1=Zero). */
		static constexpr uint8_t							I() { return (1 << 2); }														/**< IRQ Disable   (0=IRQ Enable, 1=IRQ Disable). */
		static constexpr uint8_t							D() { return (1 << 3); }														/**< Decimal Mode  (0=Normal, 1=BCD Mode for ADC/SBC opcodes). */
		static constexpr uint8_t							X() { return (1 << 4); }														/**< Break Flag    (0=IRQ/NMI, 1=RESET or BRK/PHP opcode). */
		static constexpr uint8_t							M() { return (1 << 5); }														/**< Reserved. */
		static constexpr uint8_t							V() { return (1 << 6); }														/**< Overflow      (0=No Overflow, 1=Overflow). */
		static constexpr uint8_t							N() { return (1 << 7); }														/**< Negative/Sign (0=Positive, 1=Negative). */

		/** Special addresses. */
		enum LSN_VECTORS : uint16_t {
			LSN_V_NMI										= 0xFFFA,																		/**< The address of execution during an NMI interrupt. */
			LSN_V_RESET										= 0xFFFC,																		/**< The address of execution during a reset. */
			LSN_V_IRQ_BRK									= 0xFFFE,																		/**< The address of execution during an IRQ or BRK interrupt. */
		};

		/** The registers a debugger can read and write. */
		enum LSN_DEBUG_REGISTERS : uint8_t {
			LSN_DR_A,																														/**< The accumulator. */
			LSN_DR_X,																														/**< Index register X. */
			LSN_DR_Y,																														/**< Index register Y. */
			LSN_DR_S,																														/**< The stack pointer. */
			LSN_DR_P,																														/**< The processor status. */
			LSN_DR_PC,																														/**< The program counter. */
			LSN_DR_TOTAL,
		};


		// == Types.
		/** What a debugger needs to know about the instruction being executed (see DebugReadInstruction()). */
		struct LSN_DEBUG_INSTRUCTION {
			uint64_t										ui64Cycles = 0;																		/**< The number of cycles of the instruction that have been performed, counting the cycle that fetched its opcode. */
			uint16_t										ui16Address = 0;																	/**< The address of the instruction: PC when its opcode was fetched.  For an interrupt sequence, the address of the instruction that runs when the interrupt returns. */
			uint8_t											ui8OpCode = 0;																		/**< The opcode (0 for an interrupt sequence). */
			bool											bInterrupt = false;																	/**< The CPU is performing an interrupt sequence (NMI, IRQ, or reset). */
			bool											bReset = false;																		/**< The interrupt sequence is a reset (ui16Address is then meaningless). */
			bool											bJammed = false;																	/**< The CPU executed a JAM instruction and is stopped. */
			bool											bStalled = false;																	/**< The CPU is held by DMA. */
		};

		/** The processor registers. */
		struct LSN_REGISTERS {
			uint8_t											ui8A;																			/**< A     Accumulator. */
			uint8_t											ui8X;																			/**< X     Index Register X. */
			uint8_t											ui8Y;																			/**< Y     Index Register Y. */
			uint8_t											ui8S;																			/**< S     Stack Pointer. */
			union {
				uint8_t										ui8Pc[2];																		/**< PC    Program Counter. */
				uint16_t									ui16Pc;																			/**< PC    Program Counter. */
			};
			
			uint8_t											ui8Status = 0;																	/**< The processor status register. */
		};

		typedef void (*										PfCycle)( CCpu6502 * );															/**< A function pointer for the functions that handle each cycle. */
		typedef void (*										PfTicks)( CCpu6502 * );															/**< A function pointer for the tick handlers. */

		/** An instruction. The micro-functions (pfHandler) that make up each cycle of each instruction are programmed to know what to do and can correctly pass the cycles without
		 *	using ui8TotalCycles or amAddrMode. This means pcName, ui8TotalCycles, and amAddrMode are only used for debugging, verification, printing things, etc.
		 * Since we are adding work by increasing the number of functions calls per instruction, we get that time back by not checking for addressing modes or referencing any other
		 *	tables or data.  For the sake of performance, each micro-function just knows what to do and does so in the most efficient manner possible, free from any unnecessary
		 *	branching etc.
		 * pfHandler points to an array of functions that can handle all possible cycles for a given instruction, and we use a subtractive process for eliminating optional cycles
		 *	rather than using the additive approach most commonly found in emulators.
		 */
		struct LSN_INSTR {
			PfCycle											pfHandler[LSN_M_MAX_INSTR_CYCLE_COUNT*2];										/**< Indexed by LSN_CPU_CONTEXT::ui8FuncIdx, these functions handle each cycle of the instruction. */
			uint8_t											ui8TotalCycles;																	/**< Total non-optional non-overlapping cycles in the instruction. Used only for debugging, disassembling, etc. */
			LSN_ADDRESSING_MODES							amAddrMode;																		/**< Addressing mode. Used only for debugging, disassembling, etc. */
			uint8_t											ui8Size;																		/**< Size in bytes of the instruction. Used only for debugging, disassembling, etc. */
			LSN_INSTRUCTIONS								iInstruction;																	/**< The instruction. */
			const char *									pcTypeString;																	/**< The type string of the instruction. */
		};

		/** Instruction data for assembly/disassembly. */
		struct LSN_INSTR_META_DATA {
			const char *									pcName;																			/**< The name of the instruction. */
			const char8_t *									putf8Desc;																		/**< The instruction description. */
		};


		// == Functions.
		/**
		 * Resets the CPU to a known state.
		 */
		void												ResetToKnown() {
			ResetAnalog();
			std::memset( &m_fsState.rRegs, 0, sizeof( m_fsState.rRegs ) );
			m_fsState.rRegs.ui8S = 0x0;
			m_ui64CycleCount = 0ULL;
			m_fsState.ui64InstrStartCycle = 0ULL;
			m_fsState.ui16InstrPc = 0;
			m_fsState.bInstrIsInterrupt = false;
			m_fsState.bInstrIsReset = false;
			m_fsState.ui8Operand = 0;
			m_ui64PortReadCycle[0] = m_ui64PortReadCycle[1] = ~0ULL;
			m_ui8PortReadValue[0] = m_ui8PortReadValue[1] = 0;
			m_ui8OutLatch = 0;
			m_bOutPending = false;

			m_ui16DmaAddress = 0;

			m_ui8DmaPos = m_ui8DmaValue = 0;
			m_bNmiStatusLine = false;
			m_bLastNmiStatusLine = false;
			m_bDetectedNmi = false;
			//m_bNmiStatusPhi1Flag = false;
			m_bHandleNmi = false;
			m_ui8IrqStatusLine = 0;
			m_bIrqSeenLowPhi2 = false;
			m_bIrqStatusPhi1Flag = false;
			m_bHandleIrq = false;
			m_bRdyLow = false;
			m_ui8RdyOffCnt = 0;
		}

		/**
		 * Performs an "analog" reset, allowing previous data to remain.
		 */
		void												ResetAnalog() {
			m_pfTickFunc = m_pfTickFuncCopy = &CCpu6502::Tick_NextInstructionStd;
			m_fsState.bBoundaryCrossed = false;
			m_fsState.ui16PcModify = 0;
			m_fsState.ui8SModify = 0;
			m_fsState.ui16OpCode = 0;
			m_fsStateBackup.bCopiedState = false;
			m_bRdyLow = m_bDmcDma = false;
			m_bOamDmaFirst = m_bOamDmaHalt = m_bOamDmaAligned = m_bDmcDmaHalt = m_bDmaHaltReadDone = false;
			
#ifdef LSN_CPU_VERIFY
			m_fsState.bAllowWritingToPc = true;
			m_bIsReset = m_bBrkIsReset = false;
#else
			m_fsState.bAllowWritingToPc = false;
			m_bIsReset = m_bBrkIsReset = true;
#endif	// #ifdef LSN_CPU_VERIFY

			m_fsState.pfCurInstruction = m_iInstructionSet[m_fsState.ui16OpCode].pfHandler;

			if ( m_pmbMapper ) { m_pmbMapper->Reset(); }
		}

		/**
		 * Sets m_bIsReset to true.
		 **/
		void												Reset() {
			m_bIsReset = m_bBrkIsReset = true;
		}

		/**
		 * Sets the number of cycles for which the CPU idles after power-on before it starts its reset sequence.  Takes effect at the next
		 *	power-on (ResetToKnown()).
		 *
		 * \param _ui64Cycles The number of cycles.
		 */
		void												SetPowerOnIdleCycles( uint64_t _ui64Cycles ) { m_ui64PowerOnIdleCycles = _ui64Cycles; }

		/**
		 * Performs a single PHI1 update.
		 */
		virtual void										Tick();

		/**
		 * Performs a single PHI2 update.
		 **/
		virtual void										TickPhi2();

		/**
		 * Applies the CPU's memory mapping to the bus.
		 */
		void												ApplyMemoryMap();

		/**
		 * Begins an OAM DMA transfer.
		 * 
		 * \param _ui8Val The value written to 0x4014.
		 */
		void												BeginOamDma( uint8_t _ui8Val );

		/**
		 * Begins a DMC DMA transfer.
		 * 
		 * \param _bIsRestart true if this is fetching the next byte of an ongoing sample, false if it's the first byte of a new sample transfer.
		 */
		virtual void										BeginDmcDma( bool _bIsRestart );

		/**
		 * Sets whether the CPU keeps the read it makes on a DMA's halting cycle (the 2A07).  The 2A03 repeats that read after the DMA, and the
		 *	reads it makes during the DMA can read registers alongside the DMA.  The 2A07 instead finishes the read on the halting cycle, runs any
		 *	write cycles that follow, and is halted (off the bus) on its next read cycle until the DMA ends, so each DMA costs it 1 cycle less.
		 *
		 * \param _bKeep If true, the 2A07 behavior is used.
		 */
		inline void											SetDmaKeepsHaltRead( bool _bKeep ) { m_bDmaKeepsHaltRead = _bKeep; }

		/**
		 * Begins a DMC DMA transfer.
		 */
		//void												BeginDmcDma();

		/**
		 * Notifies the class that an NMI has occurred.
		 */
		virtual void										Nmi();

		/**
		 * Clears the NMI flag.
		 */
		virtual void										ClearNmi();

		/**
		 * Signals an IRQ to be handled before the next instruction.
		 *
		 * \param _ui8Source The source of the IRQ.
		 */
		virtual void										Irq( uint8_t _ui8Source );

		/**
		 * Clears the IRQ flag.
		 *
		 * \param _ui8Source The source of the IRQ.
		 */
		virtual void										ClearIrq( uint8_t _ui8Source );

		/**
		 * Gets the status of the IRQ line.
		 *
		 * \param _ui8Source The source of the IRQ.
		 * \return Returns true if the IRQ status line is low.
		 **/
		virtual bool										GetIrqStatus( uint8_t _ui8Source ) const;


#ifdef LSN_CPU_VERIFY
		/**
		 * Runs a test given a JSON's value representing the test to run.
		 *
		 * \param _jJson The JSON file.
		 * \param _jvTest The test to run.
		 * \return Returns -1 on error, the number of cycles otherwise.
		 */
		int32_t												RunJsonTest( lson::CJson &_jJson, const lson::CJsonContainer::LSON_JSON_VALUE &_jvTest );

		/**
		 * Gets the instruction table.
		 * 
		 * \return Returns a constant pointer to the instruction table (256 entries).
		 **/
		static inline const LSN_INSTR *						InstrTable() { return m_iInstructionSet; }
#endif	// #ifdef LSN_CPU_VERIFY

		/**
		 * Sets the input poller.
		 *
		 * \param _pipPoller The input poller pointer.
		 */
		void												SetInputPoller( CInputPoller * _pipPoller ) {
			m_pipPoller = _pipPoller;
		}

		/**
		 * Sets the mapper.
		 *
		 * \param _pmbMapper A pointer to the mapper to be ticked with each CPU cycle.
		 */
		void												SetMapper( CMapperBase * _pmbMapper ) {
			m_pmbMapper = _pmbMapper;
		}

		/**
		 * Reads an architectural register for a debugger.  PC and S include the changes that are pending for the next cycle.
		 *
		 * \param _drRegister The register.
		 * \param _ui64Value Receives the value.
		 * \return Returns true if _drRegister is valid.
		 */
		bool												DebugReadRegister( LSN_DEBUG_REGISTERS _drRegister, uint64_t &_ui64Value ) const {
			const LSN_FULL_STATE & fsState = m_fsStateBackup.bCopiedState ? m_fsStateBackup : m_fsState;
			switch ( _drRegister ) {
				case LSN_DR_A : { _ui64Value = fsState.rRegs.ui8A; return true; }
				case LSN_DR_X : { _ui64Value = fsState.rRegs.ui8X; return true; }
				case LSN_DR_Y : { _ui64Value = fsState.rRegs.ui8Y; return true; }
				case LSN_DR_S : { _ui64Value = uint8_t( fsState.rRegs.ui8S + fsState.ui8SModify ); return true; }
				case LSN_DR_P : { _ui64Value = fsState.rRegs.ui8Status; return true; }
				case LSN_DR_PC : {
					_ui64Value = fsState.bAllowWritingToPc ? uint16_t( fsState.rRegs.ui16Pc + fsState.ui16PcModify ) : fsState.rRegs.ui16Pc;
					return true;
				}
				default : { return false; }
			}
		}

		/**
		 * Gets the address of the instruction being executed (PC when its opcode was fetched), which ReadRegister( LSN_DR_PC ) does not give
		 *	once the instruction has moved PC.
		 *
		 * \param _diInstruction Receives the information.
		 */
		void												DebugReadInstruction( LSN_DEBUG_INSTRUCTION &_diInstruction ) const {
			const LSN_FULL_STATE & fsState = m_fsStateBackup.bCopiedState ? m_fsStateBackup : m_fsState;
			_diInstruction.ui16Address = fsState.ui16InstrPc;
			_diInstruction.ui8OpCode = uint8_t( fsState.ui16OpCode );
			_diInstruction.ui64Cycles = (m_ui64CycleCount >= fsState.ui64InstrStartCycle) ? (m_ui64CycleCount - fsState.ui64InstrStartCycle) : 0ULL;
			_diInstruction.bInterrupt = fsState.bInstrIsInterrupt;
			_diInstruction.bReset = fsState.bInstrIsInterrupt && fsState.bInstrIsReset;
			_diInstruction.bJammed = !fsState.bInstrIsInterrupt && m_iInstructionSet[uint8_t( fsState.ui16OpCode )].iInstruction == LSN_I_JAM;
			_diInstruction.bStalled = m_bRdyLow || m_fsStateBackup.bCopiedState || m_pfTickFunc == &CCpu6502::Tick_Dma<false> || m_pfTickFunc == &CCpu6502::Tick_Dma<true>;
		}

		/**
		 * Writes an architectural register for a debugger.  Changes to PC and S that are pending for the next cycle are discarded.
		 *
		 * \param _drRegister The register.
		 * \param _ui64Value The value, which must fit in the register.
		 * \return Returns true if the register was written.
		 */
		bool												DebugWriteRegister( LSN_DEBUG_REGISTERS _drRegister, uint64_t _ui64Value ) {
			const uint64_t ui64Max = (_drRegister == LSN_DR_PC) ? 0xFFFFULL : 0xFFULL;
			if ( _drRegister >= LSN_DR_TOTAL || _ui64Value > ui64Max ) { return false; }
			LSN_FULL_STATE * pfsStates[2] = { &m_fsState, m_fsStateBackup.bCopiedState ? &m_fsStateBackup : nullptr };
			for ( auto pfsState : pfsStates ) {
				if ( !pfsState ) { continue; }
				switch ( _drRegister ) {
					case LSN_DR_A : { (*pfsState).rRegs.ui8A = uint8_t( _ui64Value ); break; }
					case LSN_DR_X : { (*pfsState).rRegs.ui8X = uint8_t( _ui64Value ); break; }
					case LSN_DR_Y : { (*pfsState).rRegs.ui8Y = uint8_t( _ui64Value ); break; }
					case LSN_DR_S : {
						(*pfsState).rRegs.ui8S = uint8_t( _ui64Value );
						(*pfsState).ui8SModify = 0;
						break;
					}
					case LSN_DR_P : { (*pfsState).rRegs.ui8Status = uint8_t( _ui64Value ); break; }
					case LSN_DR_PC : {
						(*pfsState).rRegs.ui16Pc = uint16_t( _ui64Value );
						(*pfsState).ui16PcModify = 0;
						break;
					}
					default : { break; }
				}
			}
			return true;
		}


		// == Members.
		static const LSN_INSTR_META_DATA					m_smdInstMetaData[LSN_I_TOTAL];														/**< Metadata for the instructions (for assembly and disassembly etc.) */


	protected :
		// == Types.
		/** The full state structure for instructions. */
		LSN_ALIGN( 64 )
		struct LSN_FULL_STATE {
			const PfCycle *									pfCurInstruction = nullptr;															/**< The current instruction being executed. */
			LSN_REGISTERS									rRegs;
			LSN_VECTORS										vBrkVector = LSN_V_IRQ_BRK;															/**< The vector to use inside BRK and whether to push B with status. */

			union {
				uint8_t										ui8Address[2];																		/**< An address loaded into memory before transfer to a register such as PC. */
				uint16_t									ui16Address;																		/**< An address loaded into memory before transfer to a register such as PC. */
			};
			union {
				uint8_t										ui8Pointer[2];																		/**< An address loaded into memory for indirect access. */
				uint16_t									ui16Pointer;																		/**< An address loaded into memory for indirect access. */
			};
			union {
				uint8_t										ui8Target[2];																		/**< When an address needs to be updated with L and H separately. */
				uint16_t									ui16Target;																			/**< When an address needs to be updated with L and H separately. */
			};
			uint16_t										ui16OpCode = 0;																		/**< The current opcode. */
			uint64_t										ui64InstrStartCycle = 0;															/**< The cycle on which the opcode of the current instruction was fetched. */
			uint16_t										ui16InstrPc = 0;																	/**< PC when the opcode of the current instruction was fetched (the address of the instruction). */
			bool											bInstrIsInterrupt = false;															/**< The current instruction is an interrupt sequence (NMI, IRQ, or reset) rather than an instruction fetched from ui16InstrPc. */
			bool											bInstrIsReset = false;																/**< The current interrupt sequence is a reset. */
			uint16_t										ui16PcModify = 0;																	/**< The amount by which to modify PC during the next Phi1. */
			uint8_t											ui8Operand;																			/**< The operand. */
			uint8_t											ui8SModify = 0;																		/**< The amount by which to modify S during the next Phi1. */
			uint8_t											ui8FuncIndex = 0;																	/**< The function index. */
			bool											bAllowWritingToPc = true;															/**< Allow writing to PC? */
			bool											bTakeJump = true;																	/**< Determines if a branch is taken. */
			bool											bBoundaryCrossed = false;															/**< Did we cross a page boundary? */
			bool											bPushB = false;																		/**< Push the B flag with the status byte? */
			bool											bCopiedState = false;																/**< If m_bRdyLow triggers a state copy, this is set in PHI1 after the copy and used in PHI2 to know that a copy was made and to abord PHI2 as soon as the read address has been finalized. */
		};


		// == Members.
		PfTicks												m_pfTickFunc = nullptr;																/**< The current tick function (called by Tick()). */
		PfTicks												m_pfTickFuncCopy = nullptr;															/**< A copy of the current tick, used to restore the intended original tick when control flow is changed by DMA transfers. */
		CInputPoller *										m_pipPoller = nullptr;																/**< The input poller. */
		CMapperBase *										m_pmbMapper = nullptr;																/**< The mapper, which gets ticked on each CPU cycle. */
		CSystemBase *										m_psbSystem = nullptr;																/**< Pointer to the system.  Allows access to the APU

		//const PfCycle *										m_pfCurInstruction;
		//uint8_t												m_fsState.ui8FuncIndex = 0;																	/**< The function index. */
		LSN_FULL_STATE										m_fsState;																			/**< Everything a standard instruction-cycle function can modify.  Backed up at the start of the first DMA read cycle and restored at the end after the read address for that cycle has been calculated. */
		LSN_FULL_STATE										m_fsStateBackup;																	/**< The backup of the state for the cycle that first gets interrupted by DMA and is then executed at the end of DMA. */

		uint16_t											m_ui16DmaAddress = 0;																/**< The DMA address from which to start copying. */
		uint16_t											m_ui16DmaCpuAddress = 0;															/**< The last CPU read address when DMA starts. */

		uint8_t												m_ui8DmaPos = 0;																	/**< The DMA transfer offset.*/
		uint8_t												m_ui8DmaValue = 0;																	/**< The DMA transfer value.*/

		uint64_t											m_ui64PortReadCycle[2] = { ~0ULL, ~0ULL };											/**< The CPU cycle of the last read of $4016/$4017. */
		uint8_t												m_ui8PortReadValue[2] = {};															/**< The value returned by the last read of $4016/$4017. */
		uint8_t												m_ui8OutLatch = 0;																	/**< The last value written to $4016. */

		uint8_t												m_ui8RdyOffCnt = 0;																	/**< Keeps track of on which cycle the RDY flag goes low, relative to the start of an instruction. */
		
		bool												m_bNmiStatusLine = false;															/**< The status line for NMI. */
		bool												m_bLastNmiStatusLine = false;														/**< THe last status line for NMI. */
		bool												m_bDetectedNmi = false;																/**< The edge detector for the PHI2 part of the cycle. */
		//bool												m_bNmiStatusPhi1Flag = false;														/**< The delayed latch for NMI, */
		bool												m_bHandleNmi = false;																/**< Once an NMI edge is detected, this is set to indicate that it needs to be handled on the PHI1 of the next cycle. */
		uint8_t												m_ui8IrqStatusLine = 0;																/**< The status line for IRQ. */
		bool												m_bIrqSeenLowPhi2 = false;															/**< Set if m_bIrqStatusLine is low on PHI2. */
		bool												m_bIrqStatusPhi1Flag = false;														/**< Set on Phi1 if m_bIrqSeenLowPhi2 was set. */
		bool												m_bHandleIrq = false;																/**< Once the IRQ status line is detected as having triggered, this tells us to handle an IRQ on the next instruction. */
		bool												m_bIsReset = true;																	/**< Are we resetting? */
		uint64_t											m_ui64PowerOnIdleCycles = 0;														/**< The number of cycles for which the CPU idles after power-on before it starts its reset sequence. */
		bool												m_bBrkIsReset = true;																/**< Shadows m_bIsReset, but m_bIsReset gets unset in the middle of BRK, while this lasts the whole BRK. */
		
		bool												m_bRdyLow = false;																	/**< When RDY is pulled low, reads inside opcodes abort the CPU cycle. */
		bool												m_bDmcDma = false;																	/**< A DMC DMA is pending.  It halts the CPU only while the DMC allows it. */
		bool												m_bOutPending = false;																/**< m_ui8OutLatch has not reached the controller ports yet. */
		bool												m_bDmcDmaHalt = false;																/**< The DMC DMA is still in its halt cycles, which last through the next get cycle. */
		bool												m_bOamDmaFirst = false;																/**< The next DMA cycle is the first cycle of the OAM DMA. */
		bool												m_bOamDmaHalt = false;																/**< The OAM DMA began on a get cycle, which is spent as a halt cycle. */
		bool												m_bOamDmaAligned = false;															/**< The OAM DMA has read a byte to write on the next put cycle. */
		bool												m_bDmaKeepsHaltRead = false;														/**< The CPU keeps its read on a DMA's halting cycle and is not on the bus while halted (2A07). */
		bool												m_bDmaHaltReadDone = false;															/**< The CPU made its read on a 2A07 DMA's halting cycle; it is halted on its next read cycle while the DMA continues. */
		
		static LSN_INSTR									m_iInstructionSet[256];																/**< The instruction set. */
		


#ifdef LSN_CPU_VERIFY
		// == Types.
		struct LSN_CPU_VERIFY_RAM {
			uint16_t										ui16Addr;
			uint8_t											ui8Value;
		};

		struct LSN_CPU_VERIFY_STATE {
			LSN_REGISTERS									cvrRegisters;
			std::vector<LSN_CPU_VERIFY_RAM>					vRam;
		};

		struct LSN_CPU_VERIFY_CYCLE {
			uint16_t										ui16Addr;
			uint8_t											ui8Value;
			bool											bRead;
		};

		struct LSN_CPU_VERIFY_OBJ {
			std::string										sName;
			LSN_CPU_VERIFY_STATE							cvsStart;
			LSN_CPU_VERIFY_STATE							cvsEnd;
			std::vector<LSN_CPU_VERIFY_CYCLE>				vCycles;
		};


		// == Functions.
		/**
		 * Given a JSON object and the value for the test to run, this loads the test and fills a LSN_CPU_VERIFY structure.
		 *
		 * \param _jJson The JSON file.
		 * \param _jvTest The test to run.
		 * \param _cvoTest The test structure to fill out.
		 * \return Returns true if the JSON data was successfully extracted and the test created.
		 */
		bool												GetTest( lson::CJson &_jJson, const lson::CJsonContainer::LSON_JSON_VALUE &_jvTest, LSN_CPU_VERIFY_OBJ &_cvoTest );

		/**
		 * Fills out a LSN_CPU_VERIFY_STATE structure given a JSON "initial" or "final" member.
		 *
		 * \param _jJson The JSON file.
		 * \param _jvState The bject member representing the state to load.
		 * \param _cvsState The state structure to fill.
		 * \return Returns true if the state was loaded.
		 */
		bool												LoadState( lson::CJson &_jJson, const lson::CJsonContainer::LSON_JSON_VALUE &_jvState, LSN_CPU_VERIFY_STATE &_cvsState );
#endif	// #ifdef LSN_CPU_VERIFY


		// == Functions.
		/**
		 * Fetches the next opcode and begins the next instruction.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static inline void									Tick_NextInstructionStd( CCpu6502 * _pcCpu );

		/**
		 * Performs a cycle inside an instruction.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static inline void									Tick_InstructionCycleStd( CCpu6502 * _pcCpu );

		/**
		 * Determines whether a DMA takes the current cycle.  OAM DMA always does, and DMC DMA does while the DMC allows it.
		 *
		 * \return Returns true if the CPU is halted for DMA on this cycle.
		 **/
		inline bool											DmaWantsCycle() const {
			return m_bRdyLow || (m_bDmcDma && m_psbSystem->DmcDmaAllowed());
		}

		/**
		 * Called on the first half of a read cycle while a DMA is pending or running.  If a DMA wants the cycle, the CPU state is backed up so that
		 *	the second half can halt the CPU (or, on the 2A07, finish the read as the DMA's halting cycle).  Otherwise any 2A07 DMA has ended.
		 **/
		inline void											DmaReadCycleCheck() {
			if ( DmaWantsCycle() ) {
				BackupState();
			}
			else {
				m_bDmaHaltReadDone = false;
			}
		}

		/**
		 * Called on the first half of a write cycle after a 2A07 DMA's halting cycle.  The CPU is not halted on write cycles, so the DMA spends the
		 *	cycle without the bus.
		 **/
		inline void											DmaWriteCycle() {
			if ( DmaWantsCycle() ) {
				DmaCycle<false>();
			}
			else {
				m_bDmaHaltReadDone = false;
			}
		}

		/**
		 * The DMA cycles.  The CPU stays halted on its read cycle until no DMA wants the bus, then that read cycle is executed (on the 2A03 it is
		 *	executed again; on the 2A07 the halting cycle's read was already kept, so this is the CPU's next read).
		 *
		 * \tparam _bPhi2 True for the second half of the cycle, where the DMA accesses the bus.
		 * \param _pcCpu The pointer to the CPU object.
		 */
		template <bool _bPhi2>
		static void											Tick_Dma( CCpu6502 * _pcCpu ) {
			if constexpr ( _bPhi2 ) {
				_pcCpu->DmaCycle();
				_pcCpu->m_pfTickFunc = &CCpu6502::Tick_Dma<false>;
			}
			else {
				if ( _pcCpu->DmaWantsCycle() ) {
					_pcCpu->m_pfTickFunc = &CCpu6502::Tick_Dma<true>;
				}
				else {
					_pcCpu->m_bDmaHaltReadDone = false;
					_pcCpu->m_pfTickFunc = _pcCpu->m_pfTickFuncCopy;
					_pcCpu->m_pfTickFunc( _pcCpu );
				}
			}
		}

		/**
		 * Performs the bus access of a DMA cycle.  The DMC DMA gets get cycles before the OAM DMA, the OAM DMA writes on put cycles, and every other
		 *	DMA cycle (halt, dummy, and alignment cycles) repeats the halted CPU read (except on the 2A07, where the CPU stays off the bus).  The DMC
		 *	DMA's get costs the OAM DMA its alignment.  A DMC DMA the DMC does not currently allow stays pending, even while an OAM DMA holds the CPU.
		 *
		 * \tparam _bBus If false, the CPU is using the bus on this cycle (2A07), so the DMA spends it as a halt, dummy, or alignment cycle.
		 **/
		template <bool _bBus = true>
		inline void											DmaCycle() {
			const bool bGet = (m_ui64CycleCount & 1) != 0;
			const bool bDmc = m_bDmcDma && m_psbSystem->DmcDmaAllowed();
			if ( m_bOamDmaFirst ) {
				m_bOamDmaFirst = false;
				m_bOamDmaHalt = bGet;
			}
			if ( bGet ) {
				if ( _bBus && bDmc && !m_bDmcDmaHalt ) {
					uint8_t ui8Val = DmaRead( m_psbSystem->DmcDmaAddress(), true );
					m_bDmcDma = false;
					m_bOamDmaAligned = false;
					m_psbSystem->ReceiveDmcSample( ui8Val );
				}
				else if ( _bBus && m_bRdyLow && !m_bOamDmaHalt ) {
					m_ui8DmaValue = DmaRead( uint16_t( m_ui16DmaAddress | m_ui8DmaPos ), false );
					m_bOamDmaAligned = true;
				}
				else if LSN_LIKELY( _bBus && !m_bDmaKeepsHaltRead ) {
					m_pbBus->Read( m_ui16DmaCpuAddress );
				}
				if ( bDmc ) { m_bDmcDmaHalt = false; }
				m_bOamDmaHalt = false;
			}
			else {
				if ( _bBus && m_bRdyLow && !m_bOamDmaHalt && m_bOamDmaAligned ) {
					m_pbBus->Write( LSN_PR_OAMDATA, m_ui8DmaValue );
					if ( ++m_ui8DmaPos == 0 ) {
						m_bRdyLow = m_bOamDmaAligned = false;
					}
				}
				else if LSN_LIKELY( _bBus && !m_bDmaKeepsHaltRead ) {
					m_pbBus->Read( m_ui16DmaCpuAddress );
				}
			}
		}

		/**
		 * Performs a DMA read.  The 2A03's registers respond only while the halted CPU's address is in $4000-$401F, in which case the register
		 *	selected by the low 5 bits of the DMA address is read alongside it (a bus conflict).  Otherwise DMA reads of $4000-$401F see open bus.
		 *	In a bus conflict, the byte from memory reaches only the external data bus; the register drives the internal one.  The 2A07's CPU is
		 *	off the bus during the DMA, so it has no bus conflicts.
		 *
		 * \param _ui16Addr The address read by the DMA.
		 * \param _bDmc If true, the read is for the DMC, which keeps the byte from memory.
		 * \return Returns the value received by the DMA.
		 **/
		inline uint8_t										DmaRead( uint16_t _ui16Addr, bool _bDmc ) {
			const bool bRegs = !m_bDmaKeepsHaltRead && (m_ui16DmaCpuAddress & 0xFFE0) == 0x4000;
			if ( (_ui16Addr & 0xFFE0) == 0x4000 ) {
				return bRegs ? m_pbBus->Read( _ui16Addr ) : m_pbBus->GetFloat();
			}
			const uint8_t ui8Internal = m_pbBus->GetInternal();
			uint8_t ui8Ret = m_pbBus->Read( _ui16Addr );
			if ( bRegs ) {
				m_pbBus->SetInternal( ui8Internal );
				uint8_t ui8Reg = m_pbBus->Read( uint16_t( 0x4000 | (_ui16Addr & 0x1F) ) );
				if ( !_bDmc ) { ui8Ret = ui8Reg; }
			}
			return ui8Ret;
		}

		/**
		 * Backs up the current state.
		 **/
		inline void											BackupState() {
			std::memcpy( &m_fsStateBackup, &m_fsState, sizeof( m_fsState ) );
			m_fsStateBackup.bCopiedState = true;
			//m_ui8RdyOffCnt = m_fsState.ui8FuncIndex;
		}

		/**
		 * Restores the state.
		 **/
		inline void											RestoreState() {
			std::memcpy( &m_fsState, &m_fsStateBackup, sizeof( m_fsState ) );
			m_fsStateBackup.bCopiedState = false;
		}

		/**
		 * Writing to 0x4014 initiates a DMA transfer.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL							Write4014( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			reinterpret_cast<CCpu6502 *>(_pvParm0)->BeginOamDma( _ui8Val );
		}

		/**
		 * Reads a controller port.  Reads on back-to-back cycles hold the port's output-enable line low, so on an NES the controller is clocked only
		 *	once and every read in the run returns the same value.
		 *
		 * \param _ui8Port The port to read (0 = $4016, 1 = $4017).
		 * \return Returns bits 0-4 of the port.
		 **/
		inline uint8_t										ReadPort( uint8_t _ui8Port ) {
			if ( m_ui64CycleCount != m_ui64PortReadCycle[_ui8Port] + 1 ) {
				m_ui8PortReadValue[_ui8Port] = m_pipPoller->Read( uint16_t( 0x4016 + _ui8Port ) ) & 0b00011111;
			}
			m_ui64PortReadCycle[_ui8Port] = m_ui64CycleCount;
			return m_ui8PortReadValue[_ui8Port];
		}

		/**
		 * Reading from 0x4016 gets the MSB of the current controller-1 state.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL							Read4016( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CCpu6502 * pcThis = reinterpret_cast<CCpu6502 *>(_pvParm0);
			if LSN_LIKELY( pcThis->m_pipPoller ) {
				_ui8Ret = (_ui8Ret & 0b11100000) | pcThis->ReadPort( 0 );
			}
		}

		/**
		 * Writing to 0x4016 puts bits on the controller-1 port.  The port's output pins only take the written value as the APU leaves a get cycle,
		 *	so the controllers see it at the end of the next odd cycle, and a value overwritten before then never reaches them.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL							Write4016( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CCpu6502 * pcThis = reinterpret_cast<CCpu6502 *>(_pvParm0);
			pcThis->m_ui8OutLatch = _ui8Val;
			pcThis->m_bOutPending = true;
		}

		/**
		 * Reading from 0x4017 gets the MSB of the current controller-2 state.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL							Read4017( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CCpu6502 * pcThis = reinterpret_cast<CCpu6502 *>(_pvParm0);
			if LSN_LIKELY( pcThis->m_pipPoller ) {
				_ui8Ret = (_ui8Ret & 0b11100000) | pcThis->ReadPort( 1 );
			}
		}

		/**
		 * Debug read of $4016/$4017:  the value the port returned on its last read, without polling or shifting the controller.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 The port (0 = $4016, 1 = $4017).
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL							DebugRead4016_4017( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			const CCpu6502 * pcThis = reinterpret_cast<const CCpu6502 *>(_pvParm0);
			if LSN_LIKELY( pcThis->m_pipPoller ) {
				_ui8Ret = (_ui8Ret & 0b11100000) | pcThis->m_ui8PortReadValue[_ui16Parm1 & 1];
			}
		}


		// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
		// CYCLES
		// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
		/**
		 * Performs an add-with-carry with an operand, setting flags C, N, V, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											Adc_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Adds X and m_fsState.ui8Operand, stores to either m_ui16Address or m_ui16Pointer.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr, bool _bRead = true, bool _bIncPc = false>
		static void											Add_XAndOperand_To_AddrOrPntr_8bit( CCpu6502 * _pcCpu );

		/**
		 * Adds X and m_ui16Pointer or m_ui16Address, stores to either m_ui16Address or m_ui16Pointer.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr, bool _bRead = true, bool _bIncPc = false>
		static void											Add_XAndPtrOrAddr_To_AddrOrPntr_8bit( CCpu6502 * _pcCpu );

		/**
		 * Adds X and either m_ui16Address.L or m_ui16Pointer.L, stores in either m_ui16Pointer or m_ui16Address.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr, bool _bRead = true, bool _bIncPc = false>
		static void											Add_XAndPtrOrAddr_To_AddrOrPtr( CCpu6502 * _pcCpu );

		/**
		 * Adds Y and either m_ui16Address.L or m_ui16Pointer.L, stores in either m_ui16Pointer or m_ui16Address.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr, bool _bRead = true, bool _bIncPc = false>
		static void											Add_YAndPtrOrAddr_To_AddrOrPtr( CCpu6502 * _pcCpu );

		/**
		 * Performs A = A & OP.  Sets flags C, N, and Z, increases PC.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Anc_IncPc_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs A = A & OP.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											And_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs A = (A | CONST) & X & OP.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Ane_IncPc_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs A = A & OP; A = (A >> 1) | (C << 7).  Sets flags C, V, N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											Arr_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs M <<= 1.  Sets C, N, and V.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Asl( CCpu6502 * _pcCpu );

		/**
		 * Performs A <<= 1.  Sets C, N, and V.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											AslOnA_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs A &= OP; A >>= 1.  Sets flags C, N, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Asr_IncPc_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Sets flags N, V and Z according to a bit test.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Bit_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * 1st cycle of branch instructions. Fetches opcode of next instruction and performs the check to decide which cycle comes next (or to end the instruction).
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <unsigned _uBit, unsigned _uVal>
		static void											Branch_Cycle1( CCpu6502 * _pcCpu );

		/**
		 * 1st cycle of branch instructions. Fetches opcode of next instruction and performs the check to decide which cycle comes next (or to end the instruction).
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Branch_Cycle1_Phi2( CCpu6502 * _pcCpu );

		/**
		 * 2nd cycle of branch instructions. Fetches opcode of next instruction and performs the check to decide which cycle comes next (or to end the instruction).
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Branch_Cycle2( CCpu6502 * _pcCpu );

		/**
		 * 2nd cycle of branch instructions. Fetches opcode of next instruction and performs the check to decide which cycle comes next (or to end the instruction).
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Branch_Cycle2_Phi2( CCpu6502 * _pcCpu );

		/**
		 * 3rd cycle of branch instructions. Branch was taken and might have crossed a page boundary.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Branch_Cycle3( CCpu6502 * _pcCpu );

		/**
		 * 3rd cycle of branch instructions. Branch was taken and might have crossed a page boundary.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Branch_Cycle3_Phi2( CCpu6502 * _pcCpu );

		/**
		 * 4th cycle of branch instructions. Page boundary was crossed.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Branch_Cycle4( CCpu6502 * _pcCpu );

		/**
		 * Final touches to BRK (copies m_ui16Address to m_fsState.rRegs.ui16Pc) and first cycle of the next instruction.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Brk_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Clears the carry bit.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Clc_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Clears the decimal flag.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Cld_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Clears the IRQ flag.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Cli_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Clears the overflow flag.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Clv_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Compares A with OP.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											Cmp_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Compares X with OP.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											Cpx_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Compares Y with OP.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											Cpy_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Copies m_fsState.ui8Operand to Status without the B bit.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											CopyOperandToStatusWithoutB( CCpu6502 * _pcCpu );

		/**
		 * Copies m_ui16Target to PC, optionally adjusts PC.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											CopyTargetToPc( CCpu6502 * _pcCpu );

		/**
		 * Copies from the vector to PC.h.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bEndInstr = false>
		static void											CopyVectorToPc_H_Phi2( CCpu6502 * _pcCpu );
			
		/**
		 * Copies from the vector to PC.l.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											CopyVectorToPc_L_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Performs [ADDR]--; CMP(A).  Sets flags C, N, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Dcp( CCpu6502 * _pcCpu );

		/**
		 * Performs [ADDR]--.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Dec( CCpu6502 * _pcCpu );

		/**
		 * Performs X--.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Dex_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs Y--.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Dey_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs A = A ^ OP.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											Eor_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Fetches the current opcode and increments PC.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Fetch_Opcode_IncPc_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Fetches the operand.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bEndInstr = false>
		static void											Fetch_Operand_Discard_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Fetches the operand and increments PC.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bEndInstr = false>
		static void											Fetch_Operand_IncPc_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Fetches the operand to either m_ui16Address.H or m_ui16Pointer.H and increments PC.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr, bool _bEndInstr = false>
		static void											Fetch_Operand_To_AddrOrPtr_H_IncPc_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Fetches the operand to either m_ui16Address or m_ui16Pointer and increments PC.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr>
		static void											Fetch_Operand_To_AddrOrPtr_IncPc_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Uses m_ui16Target to fix the high byte of either m_ui16Address or m_ui16Pointer.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bFromAddr, bool _bRead = true>
		static void											Fix_PtrOrAddr_To_AddrOrPtr_H( CCpu6502 * _pcCpu );

		/**
		 * Performs the Indirect Y add on the low byte.  m_ui16Address -> m_ui16Pointer or m_ui16Pointer -> m_ui16Address.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bFromAddr>
		static void											IndirectYAdd_PtrOrAddr_To_AddrOrPtr( CCpu6502 * _pcCpu );

		/**
		 * Performs OP++.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Inc( CCpu6502 * _pcCpu );

		/**
		 * Performs X++.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Inx_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs Y++.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Iny_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs M++; SBC.  Sets flags C, N, V, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Isb( CCpu6502 * _pcCpu );

		/**
		 * Copies m_ui16Address into PC.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Jmp_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Copies m_ui16Address into PC, adjusts S.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Jsr_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs A = X = S = (OP & S).  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											Las_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs A = X = OP.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											Lax_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs A = OP.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											Lda_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs X = OP.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											Ldx_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs Y = OP.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											Ldy_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs OP >>= 1.  Sets flags C, N, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Lsr( CCpu6502 * _pcCpu );

		/**
		 * Performs A >>= 1.  Sets flags C, N, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											LsrOnA_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs A = X = (A | CONST) & OP.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Lxa_IncPc_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Generic null operation.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bRead = true, bool _bIncPc = false, bool _bAdjS = false, bool _bBeginInstr = false>
		static void											Null( CCpu6502 * _pcCpu );

		/**
		 * Generic null operation for BRK that can be either a read or write, depending on RESET.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false, bool _bAdjS = false, bool _bBeginInstr = false>
		static void											Null_RorW( CCpu6502 * _pcCpu );

		/**
		 * Performs A |= Operand with m_fsState.ui8Operand.  Sets flags N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											Ora_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Sets m_fsState.ui8Operand to the status byte with Break and Reserved set.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Php( CCpu6502 * _pcCpu );

		/**
		 * Pulls the accumulator: Copies m_fsState.ui8Operand to A.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Pla_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Pulls the status byte, unsets X, sets M.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Plp_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Pulls from the stack, stores in m_fsState.ui8Operand.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <int8_t _i8SOff = 0>
		static void											Pull_To_Operand_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Pulls from the stack, stores in m_ui16Target.L.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <int8_t _i8SOff = 0>
		static void											Pull_To_Target_L_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Pushes A.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <int8_t _i8SOff = 0, bool _bEndInstr = false>
		static void											Push_A_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Pushes m_fsState.ui8Operand.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <int8_t _i8SOff = 0, bool _bEndInstr = false>
		static void											Push_Operand_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Pushes PCh with the given S offset.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <int8_t _i8SOff = 0>
		static void											Push_Pc_H_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Pushes PCl with the given S offset.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <int8_t _i8SOff = 0>
		static void											Push_Pc_L_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Pushes Status with or without B/X to the given S offset.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <int8_t _i8SOff = 0>
		static void											Push_S_Phi2( CCpu6502 * _pcCpu );

/**
		 * Reads a given hard-coded address, optionally moving to the next cycle or the previous cycle.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <uint16_t _ui16Addr, bool _bMoveBack>
		static void											ReadAddr_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Reads from m_fsState.ui8Operand, discards result.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Read_Operand_Discard_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Reads from either m_ui16Pointer or m_ui16Address and stores the low byte in either m_ui8Address[1] or m_ui8Pointer[1].
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bFromAddr, bool _bEndInstr = false>
		static void											Read_PtrOrAddr_To_AddrOrPtr_H_SamePage_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Reads either m_ui16Pointer or m_ui16Address and stores in either m_ui16Address.H or m_ui16Pointer.H.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bFromAddr>
		static void											Read_PtrOrAddr_To_AddrOrPtr_H_8Bit_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Reads either m_ui16Pointer or m_ui16Address and stores in either m_ui16Address.L or m_ui16Pointer.L.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bFromAddr>
		static void											Read_PtrOrAddr_To_AddrOrPtr_L_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Reads either m_ui16Pointer or m_ui16Address and stores in m_fsState.ui8Operand.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bFromAddr, bool _bEndInstr = false>
		static void											Read_PtrOrAddr_To_Operand_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Reads either m_ui16Pointer or m_ui16Address and stores in m_fsState.ui8Operand.  Skips a full cycle if m_fsState.bBoundaryCrossed is false (and only then is _bEndInstr checked).
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bFromAddr, bool _bEndInstr = false>
		static void											Read_PtrOrAddr_To_Operand_BoundarySkip_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Reads the stack, stores in m_fsState.ui8Operand.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bEndInstr = false>
		static void											Read_Stack_To_Operand_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Reads the stack, stores in m_ui16Target.H.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <int8_t _i8SOff = 0, bool _bEndInstr = false>
		static void											Read_Stack_To_Target_H_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Performs OP = (OP << 1) | (C); A = A & (OP).  Sets flags C, N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Rla( CCpu6502 * _pcCpu );

		/**
		 * Performs OP = (OP << 1) | (C).  Sets flags C, N, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Rol( CCpu6502 * _pcCpu );

		/**
		 * Performs OP = (OP << 1) | (C).  Sets flags C, N, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											RolOnA_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs OP = (OP >> 1) | (C << 7).  Sets flags C, N, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Ror( CCpu6502 * _pcCpu );

		/**
		 * Performs A = (A >> 1) | (C << 7).  Sets flags C, N, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											RorOnA_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs OP = (OP >> 1) | (C << 7); A += OP + C.  Sets flags C, V, N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Rra( CCpu6502 * _pcCpu );

		/**
		 * Copies m_ui16Target to PC, adjusts S.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Rti_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Adjusts PC and calls BeginInst().
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Rts_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Writes (A & X) to either m_ui16Pointer or m_ui16Address.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr>
		static void											Sax_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Performs A = A - OP + C.  Sets flags C, V, N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false>
		static void											Sbc_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs X = (A & X) - OP.  Sets flags C, N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Sbx_IncPc_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Sets the carry flag.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Sec_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Sets the decimal flag.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Sed_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Sets the IRQ flag.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Sei_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Selects the BRK vector etc.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bAdjS>
		static void											SelectBrkVectors( CCpu6502 * _pcCpu );

		/**
		 * Sets I and X.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											SetBrkFlags( CCpu6502 * _pcCpu );

		/**
		 * Illegal. Stores A & X & (high-byte of address + 1) at either m_ui16Pointer or m_ui16Address.
		 *
		 * \tparam _bToAddr If true, the target is m_fsState.ui16Address, otherwise m_fsState.ui16Pointer.
		 * \tparam _uRdyCnt The value m_ui8RdyOffCnt has on the write cycle when no DMA interrupted the instruction.
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr, unsigned _uRdyCnt>
		static void											Sha_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Illegal. Puts A & X into SP; stores A & X & (high-byte of address + 1) at the address.
		 *
		 * \tparam _bToAddr If true, the target is m_fsState.ui16Address, otherwise m_fsState.ui16Pointer.
		 * \tparam _uRdyCnt The value m_ui8RdyOffCnt has on the write cycle when no DMA interrupted the instruction.
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr, unsigned _uRdyCnt>
		static void											Shs_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Illegal. Stores X & (high-byte of address + 1) at the address.
		 *
		 * \tparam _bToAddr If true, the target is m_fsState.ui16Address, otherwise m_fsState.ui16Pointer.
		 * \tparam _uRdyCnt The value m_ui8RdyOffCnt has on the write cycle when no DMA interrupted the instruction.
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr, unsigned _uRdyCnt>
		static void											Shx_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Illegal. Stores Y & (high-byte of address + 1) at the address.
		 *
		 * \tparam _bToAddr If true, the target is m_fsState.ui16Address, otherwise m_fsState.ui16Pointer.
		 * \tparam _uRdyCnt The value m_ui8RdyOffCnt has on the write cycle when no DMA interrupted the instruction.
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr, unsigned _uRdyCnt>
		static void											Shy_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Performs OP = (OP << 1); A = A | (OP).  Sets flags C, N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Slo( CCpu6502 * _pcCpu );

		/**
		 * Performs OP = (OP >> 1); A = A ^ (OP).  Sets flags C, N and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Sre( CCpu6502 * _pcCpu );

		/**
		 * Copies A into X.  Sets flags N, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Tax_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Copies A into Y.  Sets flags N, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Tay_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Copies S into X.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Tsx_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Copies X into A.  Sets flags N, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Txa_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Copies Y into A.  Sets flags N, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Tya_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Copies X into S.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		static void											Txs_BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Writes A to either m_ui16Pointer or m_ui16Address.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr>
		static void											Write_A_To_AddrOrPtr_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Writes m_fsState.ui8Operand to either m_ui16Pointer or m_ui16Address.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr, bool _bEndInstr = false>
		static void											Write_Operand_To_AddrOrPtr_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Writes X to either m_ui16Pointer or m_ui16Address.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr>
		static void											Write_X_To_AddrOrPtr_Phi2( CCpu6502 * _pcCpu );

		/**
		 * Writes Y to either m_ui16Pointer or m_ui16Address.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bToAddr>
		static void											Write_Y_To_AddrOrPtr_Phi2( CCpu6502 * _pcCpu );
		

		/**
		 * Prepares to enter a new instruction.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 */
		template <bool _bIncPc = false, bool _bAdjS = false>
		static inline void									BeginInst( CCpu6502 * _pcCpu );

		/**
		 * Performs an add-with-carry with an operand, setting flags C, N, V, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 * \param _ui8RegVal The register value used in the comparison.
		 * \param _ui8OpVal The operand value used in the comparison.
		 */
		static inline void									Adc( CCpu6502 * _pcCpu, uint8_t &_ui8RegVal, uint8_t _ui8OpVal );

		/**
		 * Performs a compare against a register and an operand by setting flags.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 * \param _ui8RegVal The register value used in the comparison.
		 * \param _ui8OpVal The operand value used in the comparison.
		 */
		static inline void									Cmp( CCpu6502 * _pcCpu, uint8_t _ui8RegVal, uint8_t _ui8OpVal );

		/**
		 * Performs an subtract-with-carry with an operand, setting flags C, N, V, and Z.
		 *
		 * \param _pcCpu A pointer to the CCpu6502 instance.
		 * \param _ui8RegVal The register value used in the comparison.
		 * \param _ui8OpVal The operand value used in the comparison.
		 */
		static inline void									Sbc( CCpu6502 * _pcCpu, uint8_t &_ui8RegVal, uint8_t _ui8OpVal );
	};


	// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
	// DEFINITIONS
	// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
	// == Fuctions.
	/**
	 * Fetches the next opcode and begins the next instruction.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	inline void CCpu6502::Tick_NextInstructionStd( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );
	}

	/**
	 * Performs a cycle inside an instruction.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	inline void CCpu6502::Tick_InstructionCycleStd( CCpu6502 * _pcCpu ) {
		//(*CCpu6502::m_iInstructionSet[(*_pcCpu).m_fsState.ui16OpCode].pfHandler[(*_pcCpu).m_fsState.ui8FuncIndex])( _pcCpu );
		(*(*_pcCpu).m_fsState.pfCurInstruction[(*_pcCpu).m_fsState.ui8FuncIndex])( _pcCpu );
	}

	/**
	 * Prepares to enter a new instruction.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 * \param _ui16Op The instruction to begin executing.
	 */
	template <bool _bIncPc, bool _bAdjS>
	inline void CCpu6502::BeginInst( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( true );

		if constexpr ( _bIncPc ) {
			LSN_UPDATE_PC;
		}

		if constexpr ( _bAdjS ) {
			LSN_UPDATE_S;
		}
		// Enter normal instruction context.
		(*_pcCpu).m_fsState.ui8FuncIndex = 0;
		// TODO: Move this to Tick_NextInstructionStd().
		(*_pcCpu).m_pfTickFunc = (*_pcCpu).m_pfTickFuncCopy = &CCpu6502::Tick_InstructionCycleStd;
		(*_pcCpu).m_fsState.bBoundaryCrossed = false;
		(*_pcCpu).m_ui8RdyOffCnt = 0;
		LSN_INSTR_END_PHI1;
	}

	/**
	 * Performs an add-with-carry with an operand, setting flags C, N, V, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 * \param _ui8RegVal The register value used in the comparison.
	 * \param _ui8OpVal The operand value used in the comparison.
	 */
	inline void CCpu6502::Adc( CCpu6502 * _pcCpu, uint8_t &_ui8RegVal, uint8_t _ui8OpVal ) {
		uint16_t ui16Result = uint16_t( _ui8RegVal ) + uint16_t( _ui8OpVal ) + ((*_pcCpu).m_fsState.rRegs.ui8Status & C());
		lsn::SetBit<V()>( (*_pcCpu).m_fsState.rRegs.ui8Status, (~(uint16_t( _ui8RegVal ) ^ uint16_t( _ui8OpVal )) & (uint16_t( _ui8RegVal ) ^ ui16Result) & 0x0080) != 0 );
		_ui8RegVal = uint8_t( ui16Result );
		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ui16Result > 0xFF );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, _ui8RegVal == 0x00 );
		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, (_ui8RegVal & 0x80) != 0 );
	}

	/**
	 * Performs a compare against a register and an operand by setting flags.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 * \param _ui8RegVal The register value used in the comparison.
	 * \param _ui8OpVal The operand value used in the comparison.
	 */
	inline void CCpu6502::Cmp( CCpu6502 * _pcCpu, uint8_t _ui8RegVal, uint8_t _ui8OpVal ) {
		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, _ui8RegVal >= _ui8OpVal );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, _ui8RegVal == _ui8OpVal );
		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((_ui8RegVal - _ui8OpVal) & 0x80) != 0 );
	}

	/**
	 * Performs an subtract-with-carry with an operand, setting flags C, N, V, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 * \param _ui8RegVal The register value used in the comparison.
	 * \param _ui8OpVal The operand value used in the comparison.
	 */
	inline void CCpu6502::Sbc( CCpu6502 * _pcCpu, uint8_t &_ui8RegVal, uint8_t _ui8OpVal ) {
		uint16_t ui16Val = uint16_t( _ui8OpVal ) ^ 0x00FF;
		uint16_t ui16Result = uint16_t( _ui8RegVal ) + (ui16Val) + ((*_pcCpu).m_fsState.rRegs.ui8Status & C());
		lsn::SetBit<V()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((uint16_t( _ui8RegVal ) ^ ui16Result) & (ui16Val ^ ui16Result) & 0x0080) != 0 );
		_ui8RegVal = uint8_t( ui16Result );
		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ui16Result > 0xFF );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, _ui8RegVal == 0x00 );
		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, (_ui8RegVal & 0x80) != 0 );
	}

#pragma warning( pop )

}	// namespace lsn
