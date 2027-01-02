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


#include "LSNCpu6502.h"
#include "LSNInstMetaData.inl"

#ifdef LSN_CPU_VERIFY
#include "EEExpEval.h"
#endif	// #ifdef LSN_CPU_VERIFY

namespace lsn {

	// == Members.
#include "LSNCycleFuncs.inl"

	CCpu6502::CCpu6502( CCpuBus * _pbBus, CSystemBase * _psbSystem ) :
		CCpuBase( _pbBus ),
		m_psbSystem( _psbSystem ) {

		m_pfTickFunc = m_pfTickFuncCopy = &CCpu6502::Tick_NextInstructionStd;
	}
	CCpu6502::~CCpu6502() {
		ResetToKnown();
	}

	// == Functions.
	/**
	 * Performs a single PHI1 update.
	 */
	void CCpu6502::Tick() {
		/*if ( m_ui64CycleCount >= 39873593 - 2 ) {
			volatile int uiuiu = 0;
		}*/
		m_bIrqStatusPhi1Flag = m_bIrqSeenLowPhi2;
		m_bIrqSeenLowPhi2 = false;
		//m_bNmiStatusPhi1Flag = m_bDetectedNmi;

#ifndef LSN_CPU_VERIFY
		m_pmbMapper->Tick();
#endif	// #ifndef LSN_CPU_VERIFY
		if LSN_UNLIKELY( m_ui64CycleCount < m_ui64PowerOnIdleCycles ) { return; }
		m_pfTickFunc( this );
	}

	/**
	 * Performs a single PHI2 update.
	 **/
	void CCpu6502::TickPhi2() {
		m_bIrqSeenLowPhi2 |= (m_ui8IrqStatusLine != 0);

		if LSN_LIKELY( m_ui64CycleCount >= m_ui64PowerOnIdleCycles ) { m_pfTickFunc( this ); }

		if LSN_UNLIKELY( m_bOutPending && (m_ui64CycleCount & 1) ) {
			m_bOutPending = false;
			if LSN_LIKELY( m_pipPoller ) {
				m_pipPoller->PollPort( m_ui8OutLatch );
			}
		}

		m_bDetectedNmi |= (!m_bLastNmiStatusLine && m_bNmiStatusLine);
		m_bLastNmiStatusLine = m_bNmiStatusLine;

		++m_ui64CycleCount;
	}

	/**
	 * Applies the CPU's memory mapping to the bus.
	 */
	void CCpu6502::ApplyMemoryMap() {
		// Apply the CPU memory map to the bus.
		for ( uint32_t I = LSN_CPU_START; I < (LSN_CPU_START + LSN_CPU_FULL_SIZE); ++I ) {
			m_pbBus->SetReadFunc( uint16_t( I ), CCpuBus::StdRead, this, uint16_t( ((I - LSN_CPU_START) % LSN_INTERNAL_RAM) + LSN_CPU_START ) );
			m_pbBus->SetWriteFunc( uint16_t( I ), CCpuBus::StdWrite, this, uint16_t( ((I - LSN_CPU_START) % LSN_INTERNAL_RAM) + LSN_CPU_START ) );
		}
		for ( uint32_t I = 0x4000; I < 0x4015; ++I ) {
			m_pbBus->SetReadFunc( uint16_t( I ), CCpuBus::NoRead, this, uint16_t( I ) );
			m_pbBus->SetWriteFunc( uint16_t( I ), CCpuBus::NoWrite, this, uint16_t( I ) );
		}
		for ( uint32_t I = 0x4018; I < (LSN_MEM_FULL_SIZE); ++I ) {
			m_pbBus->SetReadFunc( uint16_t( I ), CCpuBus::NoRead, this, uint16_t( I ) );
			m_pbBus->SetWriteFunc( uint16_t( I ), CCpuBus::NoWrite, this, uint16_t( I ) );
		}

		// DMA transfer.
		m_pbBus->SetReadFunc( 0x4014, CCpuBus::NoRead, this, 0x4014 );
		m_pbBus->SetWriteFunc( 0x4014, CCpu6502::Write4014, this, 0x4014 );

		// Controller ports.
		m_pbBus->SetReadFunc( 0x4016, CCpu6502::Read4016, this, 0 );
		m_pbBus->SetDebugReadFunc( 0x4016, CCpu6502::DebugRead4016_4017, this, 0 );
		m_pbBus->SetWriteFunc( 0x4016, CCpu6502::Write4016, this, 0 );
		m_pbBus->SetReadFunc( 0x4017, CCpu6502::Read4017, this, 0 );
		m_pbBus->SetDebugReadFunc( 0x4017, CCpu6502::DebugRead4016_4017, this, 1 );
		m_pbBus->SetFloatMask( 0x4015, 0x00 );
	}

	/**
	 * Begins an OAM DMA transfer.
	 * 
	 * \param _ui8Val The value written to 0x4014.
	 */
	void CCpu6502::BeginOamDma( uint8_t _ui8Val ) {
		m_ui16DmaAddress = uint16_t( _ui8Val ) << 8;
		m_ui8DmaPos = 0;
		m_bOamDmaFirst = true;
		m_bOamDmaHalt = m_bOamDmaAligned = false;
		m_bRdyLow = true;		// The key to actually stopping the CPU.
	}

	/**
	 * Begins a DMC DMA transfer.  A request made while one is already pending is ignored.
	 *
	 * \param _bIsRestart true if this is fetching the next byte of an ongoing sample, false if it's the first byte of a new sample transfer.
	 */
	void CCpu6502::BeginDmcDma( bool /*_bIsRestart*/ ) {
		if ( !m_bDmcDma ) {
			m_bDmcDma = m_bDmcDmaHalt = true;
		}
	}

	/**
	 * Notifies the class that an NMI has occurred.
	 */
	void CCpu6502::Nmi() {
		m_bNmiStatusLine = true;
	}

	/**
	 * Clears the NMI flag.
	 */
	void CCpu6502::ClearNmi() {
		m_bNmiStatusLine = false;
	}

	/**
	 * Signals an IRQ to be handled before the next instruction.
	 *
	 * \param _ui8Source The source of the IRQ.
	 */
	void CCpu6502::Irq( uint8_t _ui8Source ) {
		m_ui8IrqStatusLine |= _ui8Source;

		/*if ( m_ui64CycleCount < 279340 + 42150 ) {
			char szBuffer[128];
			::sprintf_s( szBuffer, "IRQ Requested on Cycle: %u.\r\n", static_cast<uint32_t>(m_ui64CycleCount) );
			::OutputDebugStringA( szBuffer );
		}*/
	}

	/**
	 * Clears the IRQ flag.
	 *
	 * \param _ui8Source The source of the IRQ.
	 */
	void CCpu6502::ClearIrq( uint8_t _ui8Source ) {
		m_ui8IrqStatusLine &= ~_ui8Source;

		/*if ( m_ui64CycleCount < 279340 + 42150 ) {
			char szBuffer[128];
			::sprintf_s( szBuffer, "IRQ Cleared on Cycle: %u.\r\n", static_cast<uint32_t>(m_ui64CycleCount) );
			::OutputDebugStringA( szBuffer );
		}*/
	}

	/**
	 * Gets the status of the IRQ line.
	 *
	 * \param _ui8Source The source of the IRQ.
	 * \return Returns true if the IRQ status line is low.
	 **/
	bool CCpu6502::GetIrqStatus( uint8_t _ui8Source ) const {
		return (m_ui8IrqStatusLine & _ui8Source) != 0;
	}

#ifdef LSN_CPU_VERIFY
	/**
	 * Runs a test given a JSON's value representing the test to run.
	 *
	 * \param _jJson The JSON file.
	 * \param _jvTest The test to run.
	 * \return Returns -1 on error, the number of cycles otherwise.
	 */
	int32_t CCpu6502::RunJsonTest( lson::CJson &_jJson, const lson::CJsonContainer::LSON_JSON_VALUE &_jvTest ) {
		LSN_CPU_VERIFY_OBJ cvoVerifyMe;
		if ( !GetTest( _jJson, _jvTest, cvoVerifyMe ) ) { return -1; }

		// Create the initial state.
		ResetToKnown();
		m_pbBus->ApplyMap();				// Set default read/write functions.
		m_ui64CycleCount = 0;
		m_fsState.rRegs.ui8A = cvoVerifyMe.cvsStart.cvrRegisters.ui8A;
		m_fsState.rRegs.ui8S = cvoVerifyMe.cvsStart.cvrRegisters.ui8S;
		m_fsState.rRegs.ui8X = cvoVerifyMe.cvsStart.cvrRegisters.ui8X;
		m_fsState.rRegs.ui8Y = cvoVerifyMe.cvsStart.cvrRegisters.ui8Y;
		m_fsState.rRegs.ui8Status = cvoVerifyMe.cvsStart.cvrRegisters.ui8Status;
		m_fsState.rRegs.ui16Pc = cvoVerifyMe.cvsStart.cvrRegisters.ui16Pc;

		for ( auto I = cvoVerifyMe.cvsStart.vRam.size(); I--; ) {
			m_pbBus->Write( cvoVerifyMe.cvsStart.vRam[I].ui16Addr, cvoVerifyMe.cvsStart.vRam[I].ui8Value );
		}
		m_pbBus->ApplyMap();				// Set default read/write functions.

		/*if ( "10 91 3e" == cvoVerifyMe.sName ) {
			volatile int ghg = 0;
		}*/
		int32_t i32Cnt = 0;
#ifdef LSN_CYCLES_DOC
		
		std::string sLine;
#endif	// #ifdef LSN_CYCLES_DOC
		for ( auto I = cvoVerifyMe.vCycles.size(); I--; ) {
#ifdef LSN_CYCLES_DOC
			if ( i32Cnt ) {
				lsn::DebugA( (std::to_string( i32Cnt ) + ".1\t").c_str() );
			}
#endif	// #ifdef LSN_CYCLES_DOC
			Tick();

#ifdef LSN_CYCLES_DOC
			if ( i32Cnt ) {
				lsn::DebugA( ("\r\n" + std::to_string( i32Cnt ) + ".2\t").c_str() );
			}
			else {
				lsn::DebugA( " -X.2\t" );
			}
#endif	// #ifdef LSN_CYCLES_DOC
			++i32Cnt;
			m_bDetectedNmi = true;
			TickPhi2();
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "\r\n" );
#endif	// #ifdef LSN_CYCLES_DOC
			if ( m_iInstructionSet[m_fsState.ui16OpCode].iInstruction != LSN_I_JAM && m_iInstructionSet[m_fsState.ui16OpCode].iInstruction != LSN_I_BRK &&
				m_iInstructionSet[m_fsState.ui16OpCode].iInstruction != LSN_I_BPL && m_iInstructionSet[m_fsState.ui16OpCode].iInstruction != LSN_I_BNE && m_iInstructionSet[m_fsState.ui16OpCode].iInstruction != LSN_I_BVC && m_iInstructionSet[m_fsState.ui16OpCode].iInstruction != LSN_I_BVS &&
				m_iInstructionSet[m_fsState.ui16OpCode].iInstruction != LSN_I_BCC && m_iInstructionSet[m_fsState.ui16OpCode].iInstruction != LSN_I_BCS && m_iInstructionSet[m_fsState.ui16OpCode].iInstruction != LSN_I_BEQ && m_iInstructionSet[m_fsState.ui16OpCode].iInstruction != LSN_I_BMI ) {
				if ( m_bHandleNmi != (I <= 0) ) {
					::OutputDebugStringA( "\r\nDouble-check polling.\r\n" );
				}
			}
		}
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( (std::to_string( i32Cnt ) + ".1\t").c_str() );
#endif	// #ifdef LSN_CYCLES_DOC
		Tick();
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( (std::string( "\r\n" ) + std::to_string( i32Cnt ) + ".2\tRead PC\tStore as OpCode.\r\n").c_str() );
		lsn::DebugA( " +X.1\t\t\r\n\r\n\r\n" );
#endif	// #ifdef LSN_CYCLES_DOC
		
		// Verify.
#define LSN_VURIFFY( REG )																																												\
	if ( m_fsState.rRegs. ## REG != cvoVerifyMe.cvsEnd.cvrRegisters. ## REG ) {																																	\
		::OutputDebugStringA( cvoVerifyMe.sName.c_str() );																																				\
		::OutputDebugStringA( "\r\nCPU Failure: " # REG "\r\n" );																																		\
		::OutputDebugStringA( (std::string( "Expected: ") + std::to_string( cvoVerifyMe.cvsEnd.cvrRegisters. ## REG ) +																					\
			std::string( " (" ) + ee::CExpEval::ToHex( uint64_t( cvoVerifyMe.cvsEnd.cvrRegisters. ## REG ) ) + std::string( ") Got: " ) + std::to_string( m_fsState.rRegs. ## REG ) +							\
			std::string( " (" ) + ee::CExpEval::ToHex( uint64_t( m_fsState.rRegs. ## REG ) ) + std::string( ")" )).c_str() );																					\
		::OutputDebugStringA( "\r\n\r\n" );																																								\
	}

		LSN_VURIFFY( ui8A );
		LSN_VURIFFY( ui8X );
		LSN_VURIFFY( ui8Y );
		LSN_VURIFFY( ui8S );
		LSN_VURIFFY( ui8Status );
		LSN_VURIFFY( ui16Pc );
#undef LSN_VURIFFY

		if ( m_fsState.ui8FuncIndex != 0 && m_iInstructionSet[m_fsState.ui16OpCode].iInstruction != LSN_I_JAM ) {
			::OutputDebugStringA( cvoVerifyMe.sName.c_str() );
			::OutputDebugStringA( "\r\nDidn't read the end of cycle functions.\r\n" );
			::OutputDebugStringA( "\r\n\r\n" );
		}

		if ( m_pbBus->ReadWriteLog().size() != cvoVerifyMe.vCycles.size() ) {
			::OutputDebugStringA( cvoVerifyMe.sName.c_str() );
			::OutputDebugStringA( "\r\nInternal Error\r\n" );
			::OutputDebugStringA( "\r\n\r\n" );
		}
		else {
			//if ( m_pbBus->ReadWriteLog().size() != m_iInstructionSet[ui16LastInstr].
			for ( size_t I = 0; I < m_pbBus->ReadWriteLog().size(); ++I ) {
				if ( m_pbBus->ReadWriteLog()[I].ui16Address != cvoVerifyMe.vCycles[I].ui16Addr ) {
					::OutputDebugStringA( cvoVerifyMe.sName.c_str() );
					::OutputDebugStringA( "\r\nCPU Failure: Cycle Address Wrong\r\n" );
					::OutputDebugStringA( (std::string( "Expected: ") + std::to_string( cvoVerifyMe.vCycles[I].ui16Addr ) +
						std::string( " (" ) + ee::CExpEval::ToHex( uint64_t( cvoVerifyMe.vCycles[I].ui16Addr ) ) + std::string( ") Got: " ) + std::to_string( m_pbBus->ReadWriteLog()[I].ui16Address ) +
						std::string( " (" ) + ee::CExpEval::ToHex( uint64_t( m_pbBus->ReadWriteLog()[I].ui16Address ) ) + std::string( ")" ) ).c_str() );
					::OutputDebugStringA( "\r\n\r\n" );
				}
				if ( m_pbBus->ReadWriteLog()[I].ui8Value != cvoVerifyMe.vCycles[I].ui8Value ) {
					::OutputDebugStringA( cvoVerifyMe.sName.c_str() );
					::OutputDebugStringA( "\r\nCPU Failure: Cycle Value Wrong\r\n" );
					::OutputDebugStringA( (std::string( "Expected: ") + std::to_string( cvoVerifyMe.vCycles[I].ui8Value ) +
						std::string( " (" ) + ee::CExpEval::ToHex( uint64_t( cvoVerifyMe.vCycles[I].ui8Value ) ) + std::string( ") Got: " ) + std::to_string( m_pbBus->ReadWriteLog()[I].ui8Value ) +
						std::string( " (" ) + ee::CExpEval::ToHex( uint64_t( m_pbBus->ReadWriteLog()[I].ui8Value ) ) + std::string( ")" ) ).c_str() );
					::OutputDebugStringA( "\r\n\r\n" );
				}
				if ( m_pbBus->ReadWriteLog()[I].bRead != cvoVerifyMe.vCycles[I].bRead ) {
					::OutputDebugStringA( cvoVerifyMe.sName.c_str() );
					::OutputDebugStringA( "\r\nCPU Failure: Cycle Read/Write Wrong\r\n" );
					::OutputDebugStringA( (std::string( "Expected: ") + std::to_string( cvoVerifyMe.vCycles[I].bRead ) + std::string( " Got: " ) + std::to_string( m_pbBus->ReadWriteLog()[I].bRead ) ).c_str() );
					::OutputDebugStringA( "\r\n\r\n" );
				}
			}
		}
		return i32Cnt;
	}
#endif	// #ifdef LSN_CPU_VERIFY

#ifdef LSN_CPU_VERIFY
	/**
	 * Given a JSON object and the value for the test to run, this loads the test and fills a LSN_CPU_VERIFY structure.
	 *
	 * \param _jJson The JSON file.
	 * \param _jvTest The test to run.
	 * \param _cvoTest The test structure to fill out.
	 * \return Returns true if the JSON data was successfully extracted and the test created.
	 */
	bool CCpu6502::GetTest( lson::CJson &_jJson, const lson::CJsonContainer::LSON_JSON_VALUE &_jvTest, LSN_CPU_VERIFY_OBJ &_cvoTest ) {
		const lson::CJsonContainer::LSON_JSON_VALUE * pjvVal;
		// The name.
		pjvVal = _jJson.GetContainer()->GetMemberByName( _jvTest, "name" );
		if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_STRING ) {
			_cvoTest.sName = _jJson.GetContainer()->GetString( pjvVal->u.stString );
		}
		else { return false; }

		// The initial state.
		pjvVal = _jJson.GetContainer()->GetMemberByName( _jvTest, "initial" );
		if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_OBJECT ) {
			if ( !LoadState( _jJson, (*pjvVal), _cvoTest.cvsStart ) ) { return false; }
		}
		else { return false; }

		// The final state.
		pjvVal = _jJson.GetContainer()->GetMemberByName( _jvTest, "final" );
		if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_OBJECT ) {
			if ( !LoadState( _jJson, (*pjvVal), _cvoTest.cvsEnd ) ) { return false; }
		}
		else { return false; }

		// The cycles.
		pjvVal = _jJson.GetContainer()->GetMemberByName( _jvTest, "cycles" );
		if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
			for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
				const lson::CJsonContainer::LSON_JSON_VALUE & jvThis = _jJson.GetContainer()->GetValue( pjvVal->vArray[I] );
				if ( jvThis.vtType == lson::CJsonContainer::LSON_VT_ARRAY && jvThis.vArray.size() == 3 ) {
					LSN_CPU_VERIFY_CYCLE cvcCycle = {
						.ui16Addr = uint16_t( _jJson.GetContainer()->GetValue( jvThis.vArray[0] ).u.dDecimal ),
						.ui8Value = uint8_t( _jJson.GetContainer()->GetValue( jvThis.vArray[1] ).u.dDecimal ),
						.bRead = _jJson.GetContainer()->GetString( _jJson.GetContainer()->GetValue( jvThis.vArray[2] ).u.stString ) == "read",
					};
					_cvoTest.vCycles.push_back( cvcCycle );
				}
				else { return false; }
			}
		}
		else { return false; }
		return true;
	}

	/**
	 * Fills out a LSN_CPU_VERIFY_STATE structure given a JSON "initial" or "final" member.
	 *
	 * \param _jJson The JSON file.
	 * \param _jvState The bject member representing the state to load.
	 * \param _cvsState The state structure to fill.
	 * \return Returns true if the state was loaded.
	 */
	bool CCpu6502::LoadState( lson::CJson &_jJson, const lson::CJsonContainer::LSON_JSON_VALUE &_jvState, LSN_CPU_VERIFY_STATE &_cvsState ) {
		const lson::CJsonContainer::LSON_JSON_VALUE * pjvVal;

		pjvVal = _jJson.GetContainer()->GetMemberByName( _jvState, "pc" );
		if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_DECIMAL ) {
			_cvsState.cvrRegisters.ui16Pc = uint16_t( pjvVal->u.dDecimal );
		}
		else { return false; }

		pjvVal = _jJson.GetContainer()->GetMemberByName( _jvState, "s" );
		if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_DECIMAL ) {
			_cvsState.cvrRegisters.ui8S = uint8_t( pjvVal->u.dDecimal );
		}
		else { return false; }

		pjvVal = _jJson.GetContainer()->GetMemberByName( _jvState, "a" );
		if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_DECIMAL ) {
			_cvsState.cvrRegisters.ui8A = uint8_t( pjvVal->u.dDecimal );
		}
		else { return false; }

		pjvVal = _jJson.GetContainer()->GetMemberByName( _jvState, "x" );
		if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_DECIMAL ) {
			_cvsState.cvrRegisters.ui8X = uint8_t( pjvVal->u.dDecimal );
		}
		else { return false; }

		pjvVal = _jJson.GetContainer()->GetMemberByName( _jvState, "y" );
		if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_DECIMAL ) {
			_cvsState.cvrRegisters.ui8Y = uint8_t( pjvVal->u.dDecimal );
		}
		else { return false; }

		pjvVal = _jJson.GetContainer()->GetMemberByName( _jvState, "p" );
		if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_DECIMAL ) {
			_cvsState.cvrRegisters.ui8Status = uint8_t( pjvVal->u.dDecimal );
		}
		else { return false; }


		pjvVal = _jJson.GetContainer()->GetMemberByName( _jvState, "ram" );
		if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
			for ( size_t I = 0; I < pjvVal->vArray.size(); ++I ) {
				const lson::CJsonContainer::LSON_JSON_VALUE & jvThis = _jJson.GetContainer()->GetValue( pjvVal->vArray[I] );
				if ( jvThis.vtType == lson::CJsonContainer::LSON_VT_ARRAY && jvThis.vArray.size() == 2 ) {
					LSN_CPU_VERIFY_RAM cvrRam = {
						.ui16Addr = uint16_t( _jJson.GetContainer()->GetValue( jvThis.vArray[0] ).u.dDecimal ),
						.ui8Value = uint8_t( _jJson.GetContainer()->GetValue( jvThis.vArray[1] ).u.dDecimal ),
					};
					_cvsState.vRam.push_back( cvrRam );
				}
				else { return false; }
			}
		}
		else { return false; }

		return true;
	}
#endif	// #ifdef LSN_CPU_VERIFY



	// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
	// CYCLE FUNCTIONS
	// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
	/**
	 * Performs an add-with-carry with an operand, setting flags C, N, V, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::Adc_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "Result16 = u16(A) + u16(Operand) + C flag.\r\n\t\t"
			"V flag = (~(u16(A) ^ u16(Operand)) & (u16(A) ^ Result16) & 0x0080) != 0.\r\n\t\t"
			"A = u8(Result16).\r\n\t\t"
			"C flag = (Result16 > $FF), N flag = (Result16 & $80), Z flag = (A == $00)." );
#endif	// #ifdef LSN_CYCLES_DOC
		CCpu6502::BeginInst<_bIncPc>( _pcCpu );

		CCpu6502::Adc( _pcCpu, (*_pcCpu).m_fsState.rRegs.ui8A, (*_pcCpu).m_fsState.ui8Operand );
	}
	
	/**
	 * Adds X and m_fsState.ui8Operand, stores to either m_fsState.ui16Address or m_fsState.ui16Pointer.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr, bool _bRead, bool _bIncPc>
	void CCpu6502::Add_XAndOperand_To_AddrOrPntr_8bit( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( _bRead );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
#endif	// #ifdef LSN_CYCLES_DOC

		if constexpr ( _bIncPc ) {
			LSN_UPDATE_PC;
		}

		if constexpr ( _bToAddr ) {
			(*_pcCpu).m_fsState.ui16Address = uint8_t( (*_pcCpu).m_fsState.ui8Operand + (*_pcCpu).m_fsState.rRegs.ui8X );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Address = u8(Operand + X)." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			(*_pcCpu).m_fsState.ui16Pointer = uint8_t( (*_pcCpu).m_fsState.ui8Operand + (*_pcCpu).m_fsState.rRegs.ui8X );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Pointer = u8(Operand + X)." );
#endif	// #ifdef LSN_CYCLES_DOC
		}

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Adds X and m_fsState.ui16Pointer or m_fsState.ui16Address, stores to either m_fsState.ui16Address or m_fsState.ui16Pointer.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr, bool _bRead, bool _bIncPc>
	void CCpu6502::Add_XAndPtrOrAddr_To_AddrOrPntr_8bit( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( _bRead );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
#endif	// #ifdef LSN_CYCLES_DOC

		if constexpr ( _bIncPc ) {
			LSN_UPDATE_PC;
		}

		if constexpr ( _bToAddr ) {
			(*_pcCpu).m_fsState.ui16Address = uint8_t( (*_pcCpu).m_fsState.ui16Pointer + (*_pcCpu).m_fsState.rRegs.ui8X );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Address = u8(Pointer + X)." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			(*_pcCpu).m_fsState.ui16Pointer = uint8_t( (*_pcCpu).m_fsState.ui16Address + (*_pcCpu).m_fsState.rRegs.ui8X );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Pointer = u8(Address + X)." );
#endif	// #ifdef LSN_CYCLES_DOC
		}

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Adds X and either m_fsState.ui16Address.L or m_fsState.ui16Pointer.L, stores in either m_fsState.ui16Pointer or m_fsState.ui16Address.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr, bool _bRead, bool _bIncPc>
	void CCpu6502::Add_XAndPtrOrAddr_To_AddrOrPtr( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( _bRead );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
#endif	// #ifdef LSN_CYCLES_DOC

		if constexpr ( _bIncPc ) {
			LSN_UPDATE_PC;
		}

		if constexpr ( _bToAddr ) {
			(*_pcCpu).m_fsState.ui16Target = (*_pcCpu).m_fsState.ui16Pointer + (*_pcCpu).m_fsState.rRegs.ui8X;
			(*_pcCpu).m_fsState.ui8Address[0] = (*_pcCpu).m_fsState.ui8Target[0];
			(*_pcCpu).m_fsState.ui8Address[1] = (*_pcCpu).m_fsState.ui8Pointer[1];

			(*_pcCpu).m_fsState.bBoundaryCrossed = (*_pcCpu).m_fsState.ui8Pointer[1] != (*_pcCpu).m_fsState.ui8Target[1];
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Target = Pointer + X.\r\n\t\t"
				"Address.L = Target.L.\r\n\t\t"
				"Address.H = Pointer.H.\r\n\t\t"
				"BoundaryCrossed = Pointer.H != Target.H." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			(*_pcCpu).m_fsState.ui16Target = (*_pcCpu).m_fsState.ui16Address + (*_pcCpu).m_fsState.rRegs.ui8X;
			(*_pcCpu).m_fsState.ui8Pointer[0] = (*_pcCpu).m_fsState.ui8Target[0];
			(*_pcCpu).m_fsState.ui8Pointer[1] = (*_pcCpu).m_fsState.ui8Address[1];

			(*_pcCpu).m_fsState.bBoundaryCrossed = (*_pcCpu).m_fsState.ui8Address[1] != (*_pcCpu).m_fsState.ui8Target[1];
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Target = Address + X.\r\n\t\t"
				"Pointer.L = Target.L.\r\n\t\t"
				"Pointer.H = Address.H.\r\n\t\t"
				"BoundaryCrossed = Address.H != Target.H." );
#endif	// #ifdef LSN_CYCLES_DOC
		}

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Adds Y and either m_fsState.ui16Address.L or m_fsState.ui16Pointer.L, stores in either m_fsState.ui16Pointer or m_fsState.ui16Address.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr, bool _bRead, bool _bIncPc>
	void CCpu6502::Add_YAndPtrOrAddr_To_AddrOrPtr( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( _bRead );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
#endif	// #ifdef LSN_CYCLES_DOC

		if constexpr ( _bIncPc ) {
			LSN_UPDATE_PC;
		}

		if constexpr ( _bToAddr ) {
			(*_pcCpu).m_fsState.ui16Target = (*_pcCpu).m_fsState.ui16Pointer + (*_pcCpu).m_fsState.rRegs.ui8Y;
			(*_pcCpu).m_fsState.ui8Address[0] = (*_pcCpu).m_fsState.ui8Target[0];
			(*_pcCpu).m_fsState.ui8Address[1] = (*_pcCpu).m_fsState.ui8Pointer[1];

			(*_pcCpu).m_fsState.bBoundaryCrossed = (*_pcCpu).m_fsState.ui8Pointer[1] != (*_pcCpu).m_fsState.ui8Target[1];
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Target = Pointer + Y.\r\n\t\t"
				"Address.L = Target.L.\r\n\t\t"
				"Address.H = Pointer.H.\r\n\t\t"
				"BoundaryCrossed = Pointer.H != Target.H." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			(*_pcCpu).m_fsState.ui16Target = (*_pcCpu).m_fsState.ui16Address + (*_pcCpu).m_fsState.rRegs.ui8Y;
			(*_pcCpu).m_fsState.ui8Pointer[0] = (*_pcCpu).m_fsState.ui8Target[0];
			(*_pcCpu).m_fsState.ui8Pointer[1] = (*_pcCpu).m_fsState.ui8Address[1];

			(*_pcCpu).m_fsState.bBoundaryCrossed = (*_pcCpu).m_fsState.ui8Address[1] != (*_pcCpu).m_fsState.ui8Target[1];
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Target = Address + Y.\r\n\t\t"
				"Pointer.L = Target.L.\r\n\t\t"
				"Pointer.H = Address.H.\r\n\t\t"
				"BoundaryCrossed = Address.H != Target.H." );
#endif	// #ifdef LSN_CYCLES_DOC
		}

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Performs A = A & OP.  Sets flags C, N, and Z, increases PC.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Anc_IncPc_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		LSN_PRINT_PC;
		lsn::DebugA( "A &= Operand. C flag = (A & $80), N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC

		CCpu6502::BeginInst<true>( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8A &= (*_pcCpu).m_fsState.ui8Operand;

		lsn::SetBit<C() | N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );
	}

	/**
	 * Performs A = A & OP.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::And_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "A &= Operand. N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC

		CCpu6502::BeginInst<_bIncPc>( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8A &= (*_pcCpu).m_fsState.ui8Operand;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );
	}

	/**
	 * Performs A = (A | CONST) & X & OP.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Ane_IncPc_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		LSN_PRINT_PC;
		lsn::DebugA( "A = ((A | $EE) & X & Operand). N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC
		CCpu6502::BeginInst<true>( _pcCpu );

		// "N and Z are set according to the value of the accumulator before the instruction executed" does not seem to be true.
		(*_pcCpu).m_fsState.rRegs.ui8A = ((*_pcCpu).m_fsState.rRegs.ui8A | 0xEE) & (*_pcCpu).m_fsState.rRegs.ui8X & (*_pcCpu).m_fsState.ui8Operand;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );
	}

	/**
	 * Performs A = A & OP; A = (A >> 1) | (C << 7).  Sets flags C, V, N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::Arr_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "A &= Operand.\r\n\t\t"
			"HighBit = (C flag) << 7.\r\n\t\t"
			"C flag = (A & $80).\r\n\t\t"
			"A = (A >> 1) | HighBit.\r\n\t\t"
			"V flag = (C flag ^ ((A >> 5) & $01)).\r\n\t\t"
			"N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC
		CCpu6502::BeginInst<_bIncPc>( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8A &= (*_pcCpu).m_fsState.ui8Operand;
		uint8_t ui8HiBit = ((*_pcCpu).m_fsState.rRegs.ui8Status & C()) << 7;
		// It carries if the last bit gets shifted in.
		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		(*_pcCpu).m_fsState.rRegs.ui8A = ((*_pcCpu).m_fsState.rRegs.ui8A >> 1) | ui8HiBit;
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, (*_pcCpu).m_fsState.rRegs.ui8A == 0x00 );
		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<V()>( (*_pcCpu).m_fsState.rRegs.ui8Status,
			(((*_pcCpu).m_fsState.rRegs.ui8Status & C()) ^ (((*_pcCpu).m_fsState.rRegs.ui8A >> 5) & 0x1)) != 0 );
	}

	/**
	 * Performs M <<= 1.  Sets C, N, and V.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Asl( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( false );

		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & 0x80) != 0 );

		(*_pcCpu).m_fsState.ui8Operand <<= 1;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.ui8Operand );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "C flag = (Operand & $80). Operand <<= 1. N flag = (Operand & $80), Z flag = !Operand." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Performs A <<= 1.  Sets C, N, and V.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::AslOnA_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );

		(*_pcCpu).m_fsState.rRegs.ui8A <<= 1;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "C flag = (A & $80). A <<= 1. N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Performs A &= OP; A >>= 1.  Sets flags C, N, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Asr_IncPc_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		LSN_PRINT_PC;
		lsn::DebugA( "A &= Operand.\r\n\t\t"
			"C flag = (A & $01).\r\n\t\t"
			"A = (A >> 1).\r\n\t\t"
			"N flag = 0, Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC
		CCpu6502::BeginInst<true>( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8A &= (*_pcCpu).m_fsState.ui8Operand;
		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x01) != 0 );

		(*_pcCpu).m_fsState.rRegs.ui8A >>= 1;

		lsn::SetBit<N(), false>( (*_pcCpu).m_fsState.rRegs.ui8Status );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );
	}

	/**
	 * Sets flags N, V and Z according to a bit test.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Bit_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		lsn::SetBit<V()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & (1 << 6)) != 0x00 );
		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & (1 << 7)) != 0x00 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !((*_pcCpu).m_fsState.ui8Operand & (*_pcCpu).m_fsState.rRegs.ui8A) );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "V flag = (Operand & $40), N flag = (Operand & $80), Z flag = !(Operand & A)." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * 2nd cycle of branch instructions. Fetches opcode of next instruction and performs the check to decide which cycle comes next (or to end the instruction).
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <unsigned _uBit, unsigned _uVal>
	void CCpu6502::Branch_Cycle1( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( true );

		(*_pcCpu).m_fsState.bTakeJump = ((*_pcCpu).m_fsState.rRegs.ui8Status & _uBit) == (_uVal * _uBit);

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		LSN_PRINT_PC;
		lsn::DebugA( std::format( "Jump = ((P & ${:02X}) == ${:02X}).", _uBit, _uVal * _uBit ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_UPDATE_PC;

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * 1st cycle of branch instructions. Fetches opcode of next instruction and performs the check to decide which cycle comes next (or to end the instruction).
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Branch_Cycle1_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Op;
		LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.rRegs.ui16Pc, ui8Op );
		(*_pcCpu).m_fsState.ui8Operand = ui8Op;

		(*_pcCpu).m_fsState.ui16PcModify = 1;

		if ( !(*_pcCpu).m_fsState.bTakeJump ) {
			LSN_FINISH_INST( true );
		}
		else {
			(*_pcCpu).m_fsState.rRegs.ui16Pc += (*_pcCpu).m_fsState.ui16PcModify;
			(*_pcCpu).m_fsState.ui16PcModify = 0;
			(*_pcCpu).m_fsState.ui16Address = static_cast<int16_t>(static_cast<int8_t>((*_pcCpu).m_fsState.ui8Operand)) + ((*_pcCpu).m_fsState.rRegs.ui16Pc);

			(*_pcCpu).m_fsState.bBoundaryCrossed = (*_pcCpu).m_fsState.ui8Address[1] != (*_pcCpu).m_fsState.rRegs.ui8Pc[1];
			if ( !(*_pcCpu).m_fsState.bBoundaryCrossed ) {
				LSN_CHECK_INTERRUPTS;
			}

			LSN_NEXT_FUNCTION;
		}

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Read PC\tStore as Operand.\r\n\t\t" );
		lsn::DebugA( "If !Jump, poll interrupts.\r\n\t\t"
			"Otherwise Address = i16(i8(Operand)) + PC + 1.\r\n\t\t"
			"BoundaryCrossed = Address.H != (PC + 1).H.\r\n\t\t"
			"If !BoundaryCrossed, poll interrupts." );
		/*lsn::DebugA( "If !Jump, poll interrupts and end (next half-cycle is 4.1).\r\n\t\t"
			"Otherwise Address = i16(i8(Operand)) + PC + 1.\r\n\t\t"
			"BoundaryCrossed = Address.H != PC.H.\r\n\t\t"
			"If !BoundaryCrossed, poll interrupts." );*/
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_INSTR_END_PHI2;
	}

	/**
	 * 2nd cycle of branch instructions. Fetches opcode of next instruction and performs the check to decide which cycle comes next (or to end the instruction).
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Branch_Cycle2( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "Inc. PC. If !Jump, end (next half-cycle is 4.2)." );
#endif	// #ifdef LSN_CYCLES_DOC

		if ( !(*_pcCpu).m_fsState.bTakeJump ) {
			CCpu6502::BeginInst<true>( _pcCpu );
		}
		else {
			LSN_INSTR_START_PHI1( true );

			LSN_UPDATE_PC;

			LSN_NEXT_FUNCTION;

			LSN_INSTR_END_PHI1;
		}
	}

	/**
	 * 2nd cycle of branch instructions. Fetches opcode of next instruction and performs the check to decide which cycle comes next (or to end the instruction).
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Branch_Cycle2_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.rRegs.ui16Pc, ui8Tmp );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Read PC\tDiscard." );
#endif	// #ifdef LSN_CYCLES_DOC

		if ( !(*_pcCpu).m_fsState.bBoundaryCrossed ) {
			LSN_FINISH_INST( false );
		}
		else {
			LSN_NEXT_FUNCTION;
		}

		LSN_INSTR_END_PHI2;
	}

	/**
	 * 3rd cycle of branch instructions. Branch was taken and might have crossed a page boundary.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Branch_Cycle3( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "PC.L = Address.L. If !BoundaryCrossed, end (next half-cycle is 4.2)." );
#endif	// #ifdef LSN_CYCLES_DOC
		if ( !(*_pcCpu).m_fsState.bBoundaryCrossed ) {
			CCpu6502::BeginInst( _pcCpu );

			(*_pcCpu).m_fsState.rRegs.ui8Pc[0] = (*_pcCpu).m_fsState.ui8Address[0];
		}
		else {
			LSN_INSTR_START_PHI1( true );

			(*_pcCpu).m_fsState.rRegs.ui8Pc[0] = (*_pcCpu).m_fsState.ui8Address[0];
			
			LSN_NEXT_FUNCTION;

			LSN_INSTR_END_PHI1;
		}
	}

	/**
	 * 3rd cycle of branch instructions. Branch was taken and might have crossed a page boundary.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Branch_Cycle3_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.rRegs.ui16Pc, ui8Tmp );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Read PC\tDiscard. Poll interrupts." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_FINISH_INST( true );

		LSN_INSTR_END_PHI2;
	}

	/**
	 * 4th cycle of branch instructions. Page boundary was crossed.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Branch_Cycle4( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "PC.H = Address.H." );
#endif	// #ifdef LSN_CYCLES_DOC

		(*_pcCpu).m_fsState.rRegs.ui8Pc[1] = (*_pcCpu).m_fsState.ui8Address[1];
	}
		
	/**
	 * Final touches to BRK (copies m_fsState.ui16Address to m_fsState.rRegs.ui16Pc) and first cycle of the next instruction.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Brk_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );
		
		(*_pcCpu).m_bBrkIsReset = false;
		(*_pcCpu).m_fsState.rRegs.ui16Pc = (*_pcCpu).m_fsState.ui16Address;

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "PC = Address." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Clears the carry bit.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Clc_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		lsn::SetBit<C(), false>( (*_pcCpu).m_fsState.rRegs.ui8Status );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "C flag = 0." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Clears the decimal flag.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Cld_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		lsn::SetBit<D(), false>( (*_pcCpu).m_fsState.rRegs.ui8Status );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "D flag = 0." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Clears the IRQ flag.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Cli_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		lsn::SetBit<I(), false>( (*_pcCpu).m_fsState.rRegs.ui8Status );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "I flag = 0." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Clears the overflow flag.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Clv_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		lsn::SetBit<V(), false>( (*_pcCpu).m_fsState.rRegs.ui8Status );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "V flag = 0." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Compares A with OP.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::Cmp_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "C flag = (A >= Operand), N flag = ((A - Operand) & $80), Z flag = (A == Operand)." );
#endif	// #ifdef LSN_CYCLES_DOC

		CCpu6502::BeginInst<_bIncPc>( _pcCpu );

		CCpu6502::Cmp( _pcCpu, (*_pcCpu).m_fsState.rRegs.ui8A, (*_pcCpu).m_fsState.ui8Operand );
	}

	/**
	 * Compares X with OP.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::Cpx_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "C flag = (X >= Operand), N flag = ((X - Operand) & $80), Z flag = (X == Operand)." );
#endif	// #ifdef LSN_CYCLES_DOC
		CCpu6502::BeginInst<_bIncPc>( _pcCpu );

		CCpu6502::Cmp( _pcCpu, (*_pcCpu).m_fsState.rRegs.ui8X, (*_pcCpu).m_fsState.ui8Operand );
	}

	/**
	 * Compares Y with OP.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::Cpy_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "C flag = (Y >= Operand), N flag = ((Y - Operand) & $80), Z flag = (Y == Operand)." );
#endif	// #ifdef LSN_CYCLES_DOC
		CCpu6502::BeginInst<_bIncPc>( _pcCpu );

		CCpu6502::Cmp( _pcCpu, (*_pcCpu).m_fsState.rRegs.ui8Y, (*_pcCpu).m_fsState.ui8Operand );
	}

	/**
	 * Copies m_fsState.ui8Operand to Status without the B bit.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::CopyOperandToStatusWithoutB( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( true );

		constexpr uint8_t ui8Mask = CCpu6502::M() | CCpu6502::X();
		(*_pcCpu).m_fsState.rRegs.ui8Status = ((*_pcCpu).m_fsState.ui8Operand & ~ui8Mask) | ((*_pcCpu).m_fsState.rRegs.ui8Status & ui8Mask);

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "Mask = (M flag | X flag).\r\n\t\tP = (Operand & ~Mask) | (P & Mask)." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Copies m_fsState.ui16Target to PC, optionally adjusts PC.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::CopyTargetToPc( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( true );

		(*_pcCpu).m_fsState.rRegs.ui16Pc = (*_pcCpu).m_fsState.ui16Target;

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "PC = Target." );
#endif	// #ifdef LSN_CYCLES_DOC

		if constexpr ( _bIncPc ) {
			LSN_UPDATE_PC;
		}

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Copies from the vector to PC.h.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bEndInstr>
	void CCpu6502::CopyVectorToPc_H_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.vBrkVector + 1, ui8Tmp );
		(*_pcCpu).m_fsState.ui8Address[1] = ui8Tmp;

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Read Vector + 1\tStore as Address.H." );
#endif	// #ifdef LSN_CYCLES_DOC

		if constexpr ( _bEndInstr ) {
			LSN_FINISH_INST( true );
		}
		else {
			LSN_NEXT_FUNCTION;
		}

		LSN_INSTR_END_PHI2;
	}
			
	/**
	 * Copies from the vector to PC.l.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::CopyVectorToPc_L_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.vBrkVector, ui8Tmp );
		(*_pcCpu).m_fsState.ui8Address[0] = ui8Tmp;

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Read Vector\tStore as Address.L." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Performs [ADDR]--; CMP(A).  Sets flags C, N, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Dcp( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( false );

		--(*_pcCpu).m_fsState.ui8Operand;
		CCpu6502::Cmp( _pcCpu, (*_pcCpu).m_fsState.rRegs.ui8A, (*_pcCpu).m_fsState.ui8Operand );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "Operand -= 1.\r\n\t\tC flag = (A >= Operand), N flag = ((A - Operand) & $80), Z flag = (A == Operand)." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Performs [ADDR]--.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Dec( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( false );

		--(*_pcCpu).m_fsState.ui8Operand;
		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.ui8Operand );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "Operand -= 1. N flag = (Operand & $80), Z flag = !Operand." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Performs X--.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Dex_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		--(*_pcCpu).m_fsState.rRegs.ui8X;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8X & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8X );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "X -= 1. N flag = (X & $80), Z flag = !X." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Performs Y--.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Dey_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		--(*_pcCpu).m_fsState.rRegs.ui8Y;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8Y & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8Y );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "Y -= 1. N flag = (Y & $80), Z flag = !Y." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Performs A = A ^ OP.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::Eor_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "A ^= Operand. N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC

		CCpu6502::BeginInst<_bIncPc>( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8A ^= (*_pcCpu).m_fsState.ui8Operand;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );
	}

	/**
	 * Fetches the current opcode and increments PC.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Fetch_Opcode_IncPc_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Op;
		LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.rRegs.ui16Pc, ui8Op );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Read PC\tStore as OpCode." );
#endif	// #ifdef LSN_CYCLES_DOC

		(*_pcCpu).m_fsState.ui16InstrPc = (*_pcCpu).m_fsState.rRegs.ui16Pc;
		(*_pcCpu).m_fsState.ui64InstrStartCycle = (*_pcCpu).m_ui64CycleCount;
		(*_pcCpu).m_fsState.bInstrIsReset = (*_pcCpu).m_bIsReset;
		(*_pcCpu).m_fsState.bInstrIsInterrupt = false;
#ifdef LSN_CPU_VERIFY
		(*_pcCpu).m_fsState.ui16PcModify = 1;
#else
		if LSN_UNLIKELY( (*_pcCpu).m_bHandleNmi || (*_pcCpu).m_bHandleIrq || (*_pcCpu).m_bIsReset ) {
			ui8Op = 0;
			(*_pcCpu).m_fsState.bInstrIsInterrupt = true;
			(*_pcCpu).m_fsState.bPushB = false;
			(*_pcCpu).m_fsState.ui16PcModify = 0;
			(*_pcCpu).m_fsState.bAllowWritingToPc = false;
		}
		else {
			(*_pcCpu).m_fsState.bPushB = true;
			(*_pcCpu).m_fsState.ui16PcModify = 1;
		}
#endif	// #ifdef LSN_CPU_VERIFY
		(*_pcCpu).m_fsState.ui16OpCode = ui8Op;
		(*_pcCpu).m_fsState.pfCurInstruction = CCpu6502::m_iInstructionSet[(*_pcCpu).m_fsState.ui16OpCode].pfHandler;

#if 0
		char szBUffer[256];
		std::sprintf( szBUffer, "%s\t%.2X %lu %.4X\r\n", CCpu6502::m_smdInstMetaData[CCpu6502::m_iInstructionSet[(*_pcCpu).m_fsState.ui16OpCode].iInstruction].pcName, (*_pcCpu).m_fsState.ui16OpCode, (*_pcCpu).m_ui64CycleCount, (*_pcCpu).m_fsState.rRegs.ui16Pc );
		::OutputDebugStringA( szBUffer );
		if ( 0xB6FE == (*_pcCpu).m_fsState.rRegs.ui16Pc ) {
			volatile int gjhgh =0;
		}
#endif	// #if 0

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Fetches the operand.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bEndInstr>
	void CCpu6502::Fetch_Operand_Discard_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Op;
		LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.rRegs.ui16Pc, ui8Op );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Read PC\tDiscard." );
#endif	// #ifdef LSN_CYCLES_DOC

		if constexpr ( _bEndInstr ) {
			LSN_FINISH_INST( true );
		}
		else {
			LSN_NEXT_FUNCTION;
		}

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Fetches the operand and increments PC.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bEndInstr>
	void CCpu6502::Fetch_Operand_IncPc_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Op;
		LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.rRegs.ui16Pc, ui8Op );
		(*_pcCpu).m_fsState.ui8Operand = ui8Op;

		(*_pcCpu).m_fsState.ui16PcModify = 1;

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Read PC\tStore as Operand." );
#endif	// #ifdef LSN_CYCLES_DOC

		if constexpr ( _bEndInstr ) {
			LSN_FINISH_INST( true );
		}
		else {
			LSN_NEXT_FUNCTION;
		}

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Fetches the operand to either m_fsState.ui16Address.H or m_fsState.ui16Pointer.H and increments PC.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr, bool _bEndInstr>
	void CCpu6502::Fetch_Operand_To_AddrOrPtr_H_IncPc_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		if constexpr ( _bToAddr ) {
			// PC -> Address.
			LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.rRegs.ui16Pc, ui8Tmp );
			(*_pcCpu).m_fsState.ui8Address[1] = ui8Tmp;
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Read PC\tStore as Address.H." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			// PC -> Pointer.
			LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.rRegs.ui16Pc, ui8Tmp );
			(*_pcCpu).m_fsState.ui8Pointer[1] = ui8Tmp;
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Read PC\tStore as Pointer.H." );
#endif	// #ifdef LSN_CYCLES_DOC
		}

		(*_pcCpu).m_fsState.ui16PcModify = 1;
		
		if constexpr ( _bEndInstr ) {
			LSN_FINISH_INST( true );
		}
		else {
			LSN_NEXT_FUNCTION;
		}

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Fetches the operand to either m_fsState.ui16Address or m_fsState.ui16Pointer and increments PC.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr>
	void CCpu6502::Fetch_Operand_To_AddrOrPtr_IncPc_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		if constexpr ( _bToAddr ) {
			// PC -> Address.
			LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.rRegs.ui16Pc, ui8Tmp );
			(*_pcCpu).m_fsState.ui16Address = ui8Tmp;
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Read PC\tStore as Address." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			// PC -> Pointer.
			LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.rRegs.ui16Pc, ui8Tmp );
			(*_pcCpu).m_fsState.ui16Pointer = ui8Tmp;
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Read PC\tStore as Pointer." );
#endif	// #ifdef LSN_CYCLES_DOC
		}

		(*_pcCpu).m_fsState.ui16PcModify = 1;
		
		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Uses m_fsState.ui16Target to fix the high byte of either m_fsState.ui16Address or m_fsState.ui16Pointer.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bFromAddr, bool _bRead>
	void CCpu6502::Fix_PtrOrAddr_To_AddrOrPtr_H( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( _bRead );

		if constexpr ( _bFromAddr ) {
			(*_pcCpu).m_fsState.ui8Pointer[1] = (*_pcCpu).m_fsState.ui8Target[1];
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "\t" );
			lsn::DebugA( "Pointer.H = Target.H." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			(*_pcCpu).m_fsState.ui8Address[1] = (*_pcCpu).m_fsState.ui8Target[1];
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "\t" );
			lsn::DebugA( "Address.H = Target.H." );
#endif	// #ifdef LSN_CYCLES_DOC
		}		

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Performs the Indirect Y add on the low byte.  m_fsState.ui16Address -> m_fsState.ui16Pointer or m_fsState.ui16Pointer -> m_fsState.ui16Address.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bFromAddr>
	void CCpu6502::IndirectYAdd_PtrOrAddr_To_AddrOrPtr( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( true );

		if constexpr ( _bFromAddr ) {
			(*_pcCpu).m_fsState.ui16Target = (*_pcCpu).m_fsState.ui16Address + (*_pcCpu).m_fsState.rRegs.ui8Y;
			(*_pcCpu).m_fsState.ui8Pointer[0] = (*_pcCpu).m_fsState.ui8Target[0];
			(*_pcCpu).m_fsState.ui8Pointer[1] = (*_pcCpu).m_fsState.ui8Address[1];
			(*_pcCpu).m_fsState.bBoundaryCrossed = (*_pcCpu).m_fsState.ui8Pointer[1] != (*_pcCpu).m_fsState.ui8Target[1];
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "\t" );
			lsn::DebugA( "Target = Address + Y.\r\n\t\t"
				"Pointer.L = Target.L.\r\n\t\t"
				"Pointer.H = Address.H.\r\n\t\t"
				"BoundaryCrossed = Pointer.H != Target.H." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			(*_pcCpu).m_fsState.ui16Target = (*_pcCpu).m_fsState.ui16Pointer + (*_pcCpu).m_fsState.rRegs.ui8Y;
			(*_pcCpu).m_fsState.ui8Address[0] = (*_pcCpu).m_fsState.ui8Target[0];
			(*_pcCpu).m_fsState.ui8Address[1] = (*_pcCpu).m_fsState.ui8Pointer[1];
			(*_pcCpu).m_fsState.bBoundaryCrossed = (*_pcCpu).m_fsState.ui8Address[1] != (*_pcCpu).m_fsState.ui8Target[1];
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "\t" );
			lsn::DebugA( "Target = Pointer + Y.\r\n\t\t"
				"Address.L = Target.L.\r\n\t\t"
				"Address.H = Pointer.H.\r\n\t\t"
				"BoundaryCrossed = Address.H != Target.H." );
#endif	// #ifdef LSN_CYCLES_DOC
		}		

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Performs OP++.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Inc( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( false );

		++(*_pcCpu).m_fsState.ui8Operand;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.ui8Operand );
		
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "Operand += 1. N flag = (Operand & $80), Z flag = !Operand." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Performs X++.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Inx_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		++(*_pcCpu).m_fsState.rRegs.ui8X;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8X & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8X );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "X += 1. N flag = (X & $80), Z flag = !X." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Performs Y++.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Iny_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		++(*_pcCpu).m_fsState.rRegs.ui8Y;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8Y & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8Y );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "Y += 1. N flag = (Y & $80), Z flag = !Y." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Performs M++; SBC.  Sets flags C, N, V, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Isb( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( false );

		++(*_pcCpu).m_fsState.ui8Operand;
		CCpu6502::Sbc( _pcCpu, (*_pcCpu).m_fsState.rRegs.ui8A, (*_pcCpu).m_fsState.ui8Operand );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "Operand += 1.\r\n\t\t"
			"Val = u16(Operand) ^ $00FF.\r\n\t\t"
			"Result16 = u16(A) + Val + C flag.\r\n\t\t"
			"V flag = ((u16(A) ^ Result16) & (Val ^ Result16) & $0080) != 0.\r\n\t\t"
			"A = u8(Result16).\r\n\t\t"
			"C flag = (Result16 > $FF), N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Copies m_fsState.ui16Address into PC.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Jmp_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui16Pc = (*_pcCpu).m_fsState.ui16Address;
		(*_pcCpu).m_fsState.ui16PcModify = 0;

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "PC = Address." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Copies m_fsState.ui16Address into PC, adjusts S.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Jsr_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		LSN_PRINT_STACK;
		lsn::DebugA( "PC = Address." );
#endif	// #ifdef LSN_CYCLES_DOC

		CCpu6502::BeginInst<false, true>( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui16Pc = (*_pcCpu).m_fsState.ui16Address;
		(*_pcCpu).m_fsState.ui16PcModify = 0;
	}

	/**
	 * Performs A = X = S = (OP & S).  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::Las_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "A = X = S = (Operand & S). N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC

		CCpu6502::BeginInst<_bIncPc>( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8A = (*_pcCpu).m_fsState.rRegs.ui8X = (*_pcCpu).m_fsState.rRegs.ui8S = ((*_pcCpu).m_fsState.ui8Operand & (*_pcCpu).m_fsState.rRegs.ui8S);

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );
	}

	/**
	 * Performs A = X = OP.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::Lax_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "A = X = Operand. N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC

		CCpu6502::BeginInst<_bIncPc>( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8A = (*_pcCpu).m_fsState.rRegs.ui8X = (*_pcCpu).m_fsState.ui8Operand;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );
	}

	/**
	 * Performs A = OP.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::Lda_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "A = Operand. N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC

		CCpu6502::BeginInst<_bIncPc>( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8A = (*_pcCpu).m_fsState.ui8Operand;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );
	}

	/**
	 * Performs X = OP.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::Ldx_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "X = Operand. N flag = (X & $80), Z flag = !X." );
#endif	// #ifdef LSN_CYCLES_DOC

		CCpu6502::BeginInst<_bIncPc>( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8X = (*_pcCpu).m_fsState.ui8Operand;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8X & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8X );
	}

	/**
	 * Performs Y = OP.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::Ldy_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "Y = Operand. N flag = (Y & $80), Z flag = !Y." );
#endif	// #ifdef LSN_CYCLES_DOC

		CCpu6502::BeginInst<_bIncPc>( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8Y = (*_pcCpu).m_fsState.ui8Operand;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8Y & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8Y );
	}

	/**
	 * Performs OP >>= 1.  Sets flags C, N, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Lsr( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( false );

		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & 0x01) != 0 );
		(*_pcCpu).m_fsState.ui8Operand >>= 1;

		lsn::SetBit<N(), false>( (*_pcCpu).m_fsState.rRegs.ui8Status );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.ui8Operand );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "C flag = (Operand & $01). Operand >>= 1. N flag = 0, Z flag = !Operand." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Performs A >>= 1.  Sets flags C, N, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::LsrOnA_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x01) != 0 );
		(*_pcCpu).m_fsState.rRegs.ui8A >>= 1;

		lsn::SetBit<N(), false>( (*_pcCpu).m_fsState.rRegs.ui8Status );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "C flag = (A & $01). A >>= 1. N flag = 0, Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Performs A = X = (A | CONST) & OP.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Lxa_IncPc_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		LSN_PRINT_PC;
		lsn::DebugA( "For Single-Step Tests:\r\n\t\t"
			"  A = X = ((A | $EE) & Operand).\r\n\t\t"
			"Otherwise:\r\n\t\t"
			"  A = X = ((A | $FF) & Operand).\r\n\t\t"
			"N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC
		CCpu6502::BeginInst<true>( _pcCpu );

		LSN_UPDATE_PC;

#ifdef LSN_CPU_VERIFY
		(*_pcCpu).m_fsState.rRegs.ui8A = (*_pcCpu).m_fsState.rRegs.ui8X = ((*_pcCpu).m_fsState.rRegs.ui8A | 0xEE) & (*_pcCpu).m_fsState.ui8Operand;
#else
		(*_pcCpu).m_fsState.rRegs.ui8A = (*_pcCpu).m_fsState.rRegs.ui8X = ((*_pcCpu).m_fsState.rRegs.ui8A | 0xFF) & (*_pcCpu).m_fsState.ui8Operand;
#endif	// #ifdef LSN_CPU_VERIFY

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );
	}

	/**
	 * Generic null operation.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bRead, bool _bIncPc, bool _bAdjS, bool _bBeginInstr>
	void CCpu6502::Null( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		if constexpr ( _bAdjS ) {
			LSN_PRINT_STACK;
		}
		lsn::DebugA( "" );
#endif	// #ifdef LSN_CYCLES_DOC

		if constexpr ( _bBeginInstr ) {
			CCpu6502::BeginInst<_bIncPc, _bAdjS>( _pcCpu );
		}
		else {
			LSN_INSTR_START_PHI1( _bRead );

			if constexpr ( _bIncPc ) {
				LSN_UPDATE_PC;
			}
			if constexpr ( _bAdjS ) {
				LSN_UPDATE_S;
			}

			LSN_NEXT_FUNCTION;

			LSN_INSTR_END_PHI1;
		}
	}

	/**
	 * Generic null operation for BRK that can be either a read or write, depending on RESET.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc, bool _bAdjS, bool _bBeginInstr>
	void CCpu6502::Null_RorW( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		if constexpr ( _bAdjS ) {
			LSN_PRINT_STACK;
		}
		lsn::DebugA( "" );
#endif	// #ifdef LSN_CYCLES_DOC

		if constexpr ( _bBeginInstr ) {
			CCpu6502::BeginInst<_bIncPc, _bAdjS>( _pcCpu );
		}
		else {
			if LSN_UNLIKELY( (*_pcCpu).m_bIsReset ) {
				LSN_INSTR_START_PHI1( true );
			}
			else {
				LSN_INSTR_START_PHI1( false );
			}

			if constexpr ( _bIncPc ) {
				LSN_UPDATE_PC;
			}
			if constexpr ( _bAdjS ) {
				LSN_UPDATE_S;
			}

			LSN_NEXT_FUNCTION;

			LSN_INSTR_END_PHI1;
		}
	}

	/**
	 * Performs A |= Operand with m_fsState.ui8Operand.  Sets flags N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::Ora_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "A |= Operand. N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC

		CCpu6502::BeginInst<_bIncPc>( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8A |= (*_pcCpu).m_fsState.ui8Operand;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );
	}

	/**
	 * Sets m_fsState.ui8Operand to the status byte with Break and Reserved set.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Php( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( false );

		(*_pcCpu).m_fsState.ui8Operand = (*_pcCpu).m_fsState.rRegs.ui8Status;
		lsn::SetBit<X() | M(), true>( (*_pcCpu).m_fsState.ui8Operand );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( std::format( "Operand = (P | ${:02X}).", X() | M() ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Pulls the accumulator: Copies m_fsState.ui8Operand to A.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Pla_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8A = (*_pcCpu).m_fsState.ui8Operand;
		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "A = Operand. N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Pulls the status byte, unsets X, sets M.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Plp_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8Status = ((*_pcCpu).m_fsState.ui8Operand & ~X()) | M();

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "P = ((Operand & ~(X flag)) | (M flag))." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Pulls from the stack, stores in m_fsState.ui8Operand.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <int8_t _i8SOff>
	void CCpu6502::Pull_To_Operand_Phi2( CCpu6502 * _pcCpu ) {
		LSN_POP( (*_pcCpu).m_fsState.ui8Operand );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( std::format( "Read u8(S{:+}) | $0100\tStore as Operand.", _i8SOff ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Pulls from the stack, stores in m_fsState.ui16Target.L.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <int8_t _i8SOff>
	void CCpu6502::Pull_To_Target_L_Phi2( CCpu6502 * _pcCpu ) {
		LSN_POP( (*_pcCpu).m_fsState.ui8Target[0] );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( std::format( "Read u8(S{:+}) | $0100\tStore as Target.L.", _i8SOff ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Pushes A.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <int8_t _i8SOff, bool _bEndInstr>
	void CCpu6502::Push_A_Phi2( CCpu6502 * _pcCpu ) {
		LSN_PUSH( (*_pcCpu).m_fsState.rRegs.ui8A );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( std::format( "Write to u8(S{:+}) | $0100\tWrite A.", _i8SOff ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC

		if constexpr ( _bEndInstr ) {
			LSN_FINISH_INST( true );
		}
		else {
			LSN_NEXT_FUNCTION;
		}

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Pushes m_fsState.ui8Operand.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <int8_t _i8SOff, bool _bEndInstr>
	void CCpu6502::Push_Operand_Phi2( CCpu6502 * _pcCpu ) {
		LSN_PUSH( (*_pcCpu).m_fsState.ui8Operand );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( std::format( "Write to u8(S{:+}) | $0100\tWrite Operand.", _i8SOff ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC

		if constexpr ( _bEndInstr ) {
			LSN_FINISH_INST( true );
		}
		else {
			LSN_NEXT_FUNCTION;
		}

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Pushes PCh with the given S offset.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <int8_t _i8SOff>
	void CCpu6502::Push_Pc_H_Phi2( CCpu6502 * _pcCpu ) {
		if LSN_UNLIKELY( (*_pcCpu).m_bBrkIsReset ) {
			uint8_t ui8Tmp;
			LSN_INSTR_START_PHI2_READ( (0x100 | uint8_t( (*_pcCpu).m_fsState.rRegs.ui8S + _i8SOff )), ui8Tmp );
			(*_pcCpu).m_fsState.ui8SModify = uint8_t( -1L + _i8SOff );
		}
		else {
			LSN_PUSH( (*_pcCpu).m_fsState.rRegs.ui8Pc[1] );
		}

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( std::format( "Write to u8(S{:+}) | $0100\tWrite PC.H.", _i8SOff ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Pushes PCl with the given S offset.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <int8_t _i8SOff>
	void CCpu6502::Push_Pc_L_Phi2( CCpu6502 * _pcCpu ) {
		if LSN_UNLIKELY( (*_pcCpu).m_bBrkIsReset ) {
			uint8_t ui8Tmp;
			LSN_INSTR_START_PHI2_READ( (0x100 | uint8_t( (*_pcCpu).m_fsState.rRegs.ui8S + _i8SOff )), ui8Tmp );
			(*_pcCpu).m_fsState.ui8SModify = uint8_t( -1L + _i8SOff );
		}
		else {
			LSN_PUSH( (*_pcCpu).m_fsState.rRegs.ui8Pc[0] );
		}

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( std::format( "Write to u8(S{:+}) | $0100\tWrite PC.L.", _i8SOff ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Pushes Status with or without B/X to the given S offset.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <int8_t _i8SOff>
	void CCpu6502::Push_S_Phi2( CCpu6502 * _pcCpu ) {
		if LSN_UNLIKELY( (*_pcCpu).m_bBrkIsReset ) {
			uint8_t ui8Tmp;
			LSN_INSTR_START_PHI2_READ( (0x100 | uint8_t( (*_pcCpu).m_fsState.rRegs.ui8S + _i8SOff )), ui8Tmp );
			(*_pcCpu).m_fsState.ui8SModify = uint8_t( -1L + _i8SOff );
		}
		else {
			if ( (*_pcCpu).m_fsState.bPushB ) {
				LSN_PUSH( (*_pcCpu).m_fsState.rRegs.ui8Status | X() );
#ifdef LSN_CYCLES_DOC
				lsn::DebugA( std::format( "Write to u8(S{:+}) | $0100\tIf PushB, Write (P | (X flag)), otherwise write P.", _i8SOff ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC
			}
			else {
				LSN_PUSH( (*_pcCpu).m_fsState.rRegs.ui8Status );
#ifdef LSN_CYCLES_DOC
				lsn::DebugA( std::format( "Write to u8(S{:+}) | $0100\tWrite P.", _i8SOff ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC
			}
		}

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Reads a given hard-coded address, optionally moving to the next cycle or the previous cycle.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <uint16_t _ui16Addr, bool _bMoveBack>
	void CCpu6502::ReadAddr_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		LSN_INSTR_START_PHI2_READ( _ui16Addr, ui8Tmp );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( std::format( "Read ${:04X}\tDiscard.", _ui16Addr ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC

		if constexpr ( _bMoveBack ) {
			LSN_NEXT_FUNCTION_BY( -1 );
		}
		else {
			LSN_NEXT_FUNCTION;
		}
		

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Reads from m_fsState.ui8Operand, discards result.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Read_Operand_Discard_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.ui8Operand, ui8Tmp );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Read Operand\tDiscard." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Reads from either m_fsState.ui16Pointer or m_fsState.ui16Address and stores the low byte in either m_fsState.ui8Address[1] or m_fsState.ui8Pointer[1].
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bFromAddr, bool _bEndInstr>
	void CCpu6502::Read_PtrOrAddr_To_AddrOrPtr_H_SamePage_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		if constexpr ( !_bFromAddr ) {
			// Pointer -> Address.
			LSN_INSTR_START_PHI2_READ( ((*_pcCpu).m_fsState.ui8Pointer[1] << 8) | uint8_t( (*_pcCpu).m_fsState.ui8Pointer[0] + 1 ), ui8Tmp );
			(*_pcCpu).m_fsState.ui8Address[1] = ui8Tmp;
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Read (Pointer.H << 8) | u8(Pointer.L + 1)\tStore as Address.H." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			// Address -> Pointer.
			LSN_INSTR_START_PHI2_READ( ((*_pcCpu).m_fsState.ui8Address[1] << 8) | uint8_t( (*_pcCpu).m_fsState.ui8Address[0] + 1 ), ui8Tmp );
			(*_pcCpu).m_fsState.ui8Pointer[1] = ui8Tmp;
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Read (Address.H << 8) | u8(Address.L + 1)\tStore as Pointer.H." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		
		if constexpr ( _bEndInstr ) {
			LSN_FINISH_INST( true );
		}
		else {
			LSN_NEXT_FUNCTION;
		}

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Reads either m_fsState.ui16Pointer or m_fsState.ui16Address and stores in either m_fsState.ui16Address.H or m_fsState.ui16Pointer.H.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bFromAddr>
	void CCpu6502::Read_PtrOrAddr_To_AddrOrPtr_H_8Bit_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		if constexpr ( !_bFromAddr ) {
			// Pointer -> Address.
			LSN_INSTR_START_PHI2_READ( uint8_t( (*_pcCpu).m_fsState.ui16Pointer + 1 ), ui8Tmp );
			(*_pcCpu).m_fsState.ui8Address[1] = ui8Tmp;
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Read u8(Pointer + 1)\tStore as Address.H." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			// Address -> Pointer.
			LSN_INSTR_START_PHI2_READ( uint8_t( (*_pcCpu).m_fsState.ui16Address + 1 ), ui8Tmp );
			(*_pcCpu).m_fsState.ui8Pointer[1] = ui8Tmp;
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Read u8(Address + 1)\tStore as Pointer.H." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		
		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Reads either m_fsState.ui16Pointer or m_fsState.ui16Address and stores in either m_fsState.ui16Address.L or m_fsState.ui16Pointer.L.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bFromAddr>
	void CCpu6502::Read_PtrOrAddr_To_AddrOrPtr_L_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		if constexpr ( !_bFromAddr ) {
			// Pointer -> Address.
			LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.ui16Pointer, ui8Tmp );
			(*_pcCpu).m_fsState.ui16Address = ui8Tmp;
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Read Pointer\tStore as Address." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			// Address -> Pointer.
			LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.ui16Address, ui8Tmp );
			(*_pcCpu).m_fsState.ui16Pointer = ui8Tmp;
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Read Address\tStore as Pointer." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		
		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Reads either m_fsState.ui16Pointer or m_fsState.ui16Address and stores in m_fsState.ui8Operand.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bFromAddr, bool _bEndInstr>
	void CCpu6502::Read_PtrOrAddr_To_Operand_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		if constexpr ( _bFromAddr ) {
			LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.ui16Address, ui8Tmp );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Read Address\tStore as Operand." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.ui16Pointer, ui8Tmp );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Read Pointer\tStore as Operand." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		(*_pcCpu).m_fsState.ui8Operand = ui8Tmp;

		if constexpr ( _bEndInstr ) {
			LSN_FINISH_INST( true );
		}
		else {
			LSN_NEXT_FUNCTION;
		}

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Reads either m_fsState.ui16Pointer or m_fsState.ui16Address and stores in m_fsState.ui8Operand.  Skips a full cycle if m_fsState.bBoundaryCrossed is false (and only then is _bEndInstr checked).
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bFromAddr, bool _bEndInstr>
	void CCpu6502::Read_PtrOrAddr_To_Operand_BoundarySkip_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		if constexpr ( _bFromAddr ) {
			LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.ui16Address, ui8Tmp );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Read Address\tStore as Operand." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			LSN_INSTR_START_PHI2_READ( (*_pcCpu).m_fsState.ui16Pointer, ui8Tmp );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Read Pointer\tStore as Operand." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		(*_pcCpu).m_fsState.ui8Operand = ui8Tmp;
		
		if ( !(*_pcCpu).m_fsState.bBoundaryCrossed ) {
			// No page boundaries were crossed.  We can optionally end, but must always skip 2 extra functions.
			if constexpr ( _bEndInstr ) {
				LSN_FINISH_INST( true );			// Gives us a LSN_NEXT_FUNCTION.
				LSN_NEXT_FUNCTION_BY( 2 );			// Add 2 more.
			}
			else {
				LSN_NEXT_FUNCTION_BY( 3 );
			}
		}
		else {
			// A page boundary was crossed, so we can't skip anything or end early.  Keep going normally.
			LSN_NEXT_FUNCTION;
		}
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( " If !BoundaryCrossed, skip the next cycle." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Reads the stack, stores in m_fsState.ui8Operand.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bEndInstr>
	void CCpu6502::Read_Stack_To_Operand_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		LSN_INSTR_START_PHI2_READ( 0x100 | (*_pcCpu).m_fsState.rRegs.ui8S, ui8Tmp );
		(*_pcCpu).m_fsState.ui8Operand = ui8Tmp;

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Read (S | $0100)\tStore as Operand." );
#endif	// #ifdef LSN_CYCLES_DOC
		
		if constexpr ( _bEndInstr ) {
			LSN_FINISH_INST( true );
		}
		else {
			LSN_NEXT_FUNCTION;
		}

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Reads the stack, stores in m_fsState.ui16Target.H.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <int8_t _i8SOff, bool _bEndInstr>
	void CCpu6502::Read_Stack_To_Target_H_Phi2( CCpu6502 * _pcCpu ) {
		uint8_t ui8Tmp;
		LSN_INSTR_START_PHI2_READ( 0x100 | uint8_t( (*_pcCpu).m_fsState.rRegs.ui8S + _i8SOff ), ui8Tmp );
		(*_pcCpu).m_fsState.ui8Target[1] = ui8Tmp;

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( std::format( "Read u8(S{:+}) | $0100\tStore as Target.H.", _i8SOff ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC
		
		if constexpr ( _bEndInstr ) {
			LSN_FINISH_INST( true );
		}
		else {
			LSN_NEXT_FUNCTION;
		}

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Performs OP = (OP << 1) | (C); A = A & (OP).  Sets flags C, N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Rla( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( false );

		uint8_t ui8LowBit = (*_pcCpu).m_fsState.rRegs.ui8Status & C();

		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & 0x80) != 0 );
		(*_pcCpu).m_fsState.ui8Operand = ((*_pcCpu).m_fsState.ui8Operand << 1) | ui8LowBit;
		(*_pcCpu).m_fsState.rRegs.ui8A &= (*_pcCpu).m_fsState.ui8Operand;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "LowBit = C flag. C flag = (Operand & $80).\r\n\t\t"
			"Operand = (Operand << 1) | LowBit.\r\n\t\t"
			"A &= Operand.\r\n\t\t"
			"N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Performs OP = (OP << 1) | (C).  Sets flags C, N, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Rol( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( false );

		uint8_t ui8LowBit = (*_pcCpu).m_fsState.rRegs.ui8Status & C();

		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & 0x80) != 0 );
		(*_pcCpu).m_fsState.ui8Operand = ((*_pcCpu).m_fsState.ui8Operand << 1) | ui8LowBit;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.ui8Operand );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "LowBit = C flag. C flag = (Operand & $80).\r\n\t\t"
			"Operand = (Operand << 1) | LowBit.\r\n\t\t"
			"N flag = (Operand & $80), Z flag = !Operand." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Performs OP = (OP << 1) | (C).  Sets flags C, N, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::RolOnA_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		uint8_t ui8LowBit = (*_pcCpu).m_fsState.rRegs.ui8Status & C();

		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		(*_pcCpu).m_fsState.rRegs.ui8A = ((*_pcCpu).m_fsState.rRegs.ui8A << 1) | ui8LowBit;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "LowBit = C flag. C flag = (A & $80).\r\n\t\t"
			"A = (A << 1) | LowBit.\r\n\t\t"
			"N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Performs OP = (OP >> 1) | (C << 7).  Sets flags C, N, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Ror( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( false );

		uint8_t ui8HiBit = ((*_pcCpu).m_fsState.rRegs.ui8Status & C()) << 7;

		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & 0x01) != 0 );
		(*_pcCpu).m_fsState.ui8Operand = ((*_pcCpu).m_fsState.ui8Operand >> 1) | ui8HiBit;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.ui8Operand );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "HiBit = (C flag) << 7. C flag = (Operand & $01).\r\n\t\t"
			"Operand = (Operand >> 1) | HiBit.\r\n\t\t"
			"N flag = (Operand & $80), Z flag = !Operand." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Performs A = (A >> 1) | (C << 7).  Sets flags C, N, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::RorOnA_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		uint8_t ui8HiBit = ((*_pcCpu).m_fsState.rRegs.ui8Status & C()) << 7;

		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x01) != 0 );
		(*_pcCpu).m_fsState.rRegs.ui8A = ((*_pcCpu).m_fsState.rRegs.ui8A >> 1) | ui8HiBit;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "HiBit = (C flag) << 7. C flag = (A & $01).\r\n\t\t"
			"A = (A >> 1) | HiBit.\r\n\t\t"
			"N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Performs OP = (OP >> 1) | (C << 7); A += OP + C.  Sets flags C, V, N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Rra( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( false );

		uint8_t ui8HiBit = ((*_pcCpu).m_fsState.rRegs.ui8Status & C()) << 7;

		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & 0x01) != 0 );
		(*_pcCpu).m_fsState.ui8Operand = ((*_pcCpu).m_fsState.ui8Operand >> 1) | ui8HiBit;

		CCpu6502::Adc( _pcCpu, (*_pcCpu).m_fsState.rRegs.ui8A, (*_pcCpu).m_fsState.ui8Operand );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "HiBit = (C flag) << 7. C flag = (Operand & $01).\r\n\t\t"
			"Operand = (Operand >> 1) | HiBit.\r\n\t\t"
			"Result16 = u16(A) + u16(Operand) + C flag.\r\n\t\t"
			"V flag = (~(u16(A) ^ u16(Operand)) & (u16(A) ^ Result16) & $0080) != 0.\r\n\t\t"
			"A = u8(Result16).\r\n\t\t"
			"C flag = (Result16 > $FF), N flag = (A & $80), Z flag = !A.");
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Copies m_ui16Target to PC, adjusts S.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Rti_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		//LSN_UPDATE_S;

		(*_pcCpu).m_fsState.rRegs.ui16Pc = (*_pcCpu).m_fsState.ui16Target;

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "PC = Target.");
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Adjusts PC and calls BeginInst().
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Rts_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		LSN_PRINT_PC;
		lsn::DebugA( "" );
#endif	// #ifdef LSN_CYCLES_DOC

		CCpu6502::BeginInst<true>( _pcCpu );
	}

	/**
	 * Writes (A & X) to either m_fsState.ui16Pointer or m_fsState.ui16Address.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr>
	void CCpu6502::Sax_Phi2( CCpu6502 * _pcCpu ) {
		if constexpr ( _bToAddr ) {
			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui16Address, (*_pcCpu).m_fsState.rRegs.ui8A & (*_pcCpu).m_fsState.rRegs.ui8X );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Write to Address\tWrite (A & X)." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui16Pointer, (*_pcCpu).m_fsState.rRegs.ui8A & (*_pcCpu).m_fsState.rRegs.ui8X );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "Write to Pointer\tWrite (A & X)." );
#endif	// #ifdef LSN_CYCLES_DOC
		}

		LSN_FINISH_INST( true );

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Performs A = A - OP + C.  Sets flags C, V, N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bIncPc>
	void CCpu6502::Sbc_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		if constexpr ( _bIncPc ) {
			LSN_PRINT_PC;
		}
		lsn::DebugA( "Val = u16(Operand) ^ $00FF.\r\n\t\t"
			"Result16 = u16(A) + Val + C flag.\r\n\t\t"
			"V flag = ((u16(A) ^ Result16) & (Val ^ Result16) & $0080) != 0.\r\n\t\t"
			"A = u8(Result16).\r\n\t\t"
			"C flag = (Result16 > $FF), N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC

		CCpu6502::BeginInst<_bIncPc>( _pcCpu );

		CCpu6502::Sbc( _pcCpu, (*_pcCpu).m_fsState.rRegs.ui8A, (*_pcCpu).m_fsState.ui8Operand );
	}

	/**
	 * Performs X = (A & X) - OP.  Sets flags C, N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Sbx_IncPc_BeginInst( CCpu6502 * _pcCpu ) {
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		LSN_PRINT_PC;
		lsn::DebugA( "AnX = (A & X).\r\n\t\t"
			"C flag = (AnX >= Operand).\r\n\t\t"
			"X = AnX - Operand.\r\n\t\t"
			"N flag = (X & $80), Z flag = !X." );
#endif	// #ifdef LSN_CYCLES_DOC

		CCpu6502::BeginInst<true>( _pcCpu );

		const uint8_t ui8AnX = ((*_pcCpu).m_fsState.rRegs.ui8A & (*_pcCpu).m_fsState.rRegs.ui8X);
		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ui8AnX >= (*_pcCpu).m_fsState.ui8Operand );
		(*_pcCpu).m_fsState.rRegs.ui8X = ui8AnX - (*_pcCpu).m_fsState.ui8Operand;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8X & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8X );
	}

	/**
	 * Sets the carry flag.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Sec_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		lsn::SetBit<C(), true>( (*_pcCpu).m_fsState.rRegs.ui8Status );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "C flag = 1." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Sets the decimal flag.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Sed_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		lsn::SetBit<D(), true>( (*_pcCpu).m_fsState.rRegs.ui8Status );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "D flag = 1." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Sets the IRQ flag.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Sei_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		lsn::SetBit<I(), true>( (*_pcCpu).m_fsState.rRegs.ui8Status );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "I flag = 1." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Selects the BRK vector etc.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bAdjS>
	void CCpu6502::SelectBrkVectors( CCpu6502 * _pcCpu ) {
		
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
#endif	// #ifdef LSN_CYCLES_DOC

		if constexpr ( _bAdjS ) {
			if LSN_UNLIKELY( (*_pcCpu).m_bIsReset ) {
				LSN_INSTR_START_PHI1( true );
			}
			else {
				LSN_INSTR_START_PHI1( false );
			}
#ifdef LSN_CYCLES_DOC
			LSN_PRINT_STACK;
#endif	// #ifdef LSN_CYCLES_DOC
			LSN_UPDATE_S;
		}
		else {
			// A reset's pushes are reads.
			if LSN_UNLIKELY( (*_pcCpu).m_bIsReset ) {
				LSN_INSTR_START_PHI1( true );
			}
			else {
				LSN_INSTR_START_PHI1( false );
			}
		}

#ifdef LSN_CPU_VERIFY
		(*_pcCpu).m_fsState.vBrkVector = LSN_V_IRQ_BRK;
		(*_pcCpu).m_fsState.bPushB = true;

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Use Interrupt flags to select Vector.\r\n\t\t"
			"If RESET, Vector = $FFFC.\r\n\t\t"
			"Else if NMI, Vector = $FFFA.\r\n\t\t"
			"Else if IRQ/BRK, Vector = $FFFE.\r\n\t\t"
			"If not BRK, PushB = false." );
#endif	// #ifdef LSN_CYCLES_DOC
#else

		// Select vector to use.
		if ( (*_pcCpu).m_bIsReset ) {
			(*_pcCpu).m_fsState.vBrkVector = LSN_V_RESET;
			//(*_pcCpu).m_fsState.bPushB = false;
			(*_pcCpu).m_bIsReset = false;
		}
		else if ( (*_pcCpu).m_bDetectedNmi ) {
			(*_pcCpu).m_fsState.vBrkVector = LSN_V_NMI;
			//(*_pcCpu).m_fsState.bPushB = false;
		}
		else if ( (*_pcCpu).m_bHandleIrq ) {
			(*_pcCpu).m_fsState.vBrkVector = LSN_V_IRQ_BRK;
			//(*_pcCpu).m_fsState.bPushB = false;
		}
		else {
			(*_pcCpu).m_fsState.vBrkVector = LSN_V_IRQ_BRK;
			//(*_pcCpu).m_fsState.bPushB = true;
		}

		if LSN_LIKELY( !(*_pcCpu).m_bRdyLow ) {
			if ( (*_pcCpu).m_bDetectedNmi ) {
				(*_pcCpu).m_bHandleNmi = (*_pcCpu).m_bDetectedNmi = /*(*_pcCpu).m_bNmiStatusPhi1Flag =*/ false;
				(*_pcCpu).m_bNmiStatusLine = false;
			}
			(*_pcCpu).m_bHandleIrq = false;
		}
#endif	// #ifdef LSN_CPU_VERIFY

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Sets I and X.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::SetBrkFlags( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( true );

		lsn::SetBit<I() | M(), true>( (*_pcCpu).m_fsState.rRegs.ui8Status );
		lsn::SetBit<X(), false>( (*_pcCpu).m_fsState.rRegs.ui8Status );
		(*_pcCpu).m_fsState.bAllowWritingToPc = true;

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\tI flag = 1, M flag = 1, X flag = 0.\r\n\t\t"
			"Enable updates to PC (disabled by NMI/IRQ)." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Illegal. Stores A & X & (high-byte of address + 1) at either m_fsState.ui16Pointer or m_fsState.ui16Address.
	 *
	 * \tparam _bToAddr If true, the target is m_fsState.ui16Address, otherwise m_fsState.ui16Pointer.
	 * \tparam _uRdyCnt The value m_ui8RdyOffCnt has on the write cycle when no DMA interrupted the instruction.
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr, unsigned _uRdyCnt>
	void CCpu6502::Sha_Phi2( CCpu6502 * _pcCpu ) {		
		if constexpr ( _bToAddr ) {
			uint16_t ui16AddrHigh = (*_pcCpu).m_fsState.ui8Address[1];
			
			uint16_t ui16ValueReg = (*_pcCpu).m_fsState.rRegs.ui8A & (*_pcCpu).m_fsState.rRegs.ui8X;
			
			if ( (*_pcCpu).m_fsState.bBoundaryCrossed ) {
				ui16AddrHigh &= ui16ValueReg;
			}
			
			uint16_t ui16Value;
			if ( (*_pcCpu).m_ui8RdyOffCnt == _uRdyCnt + 1 ) {
				ui16Value = ui16ValueReg;
			}
			else {
				uint16_t ui16BaseHighPlus1 = (*_pcCpu).m_fsState.ui8Address[1];
				if ( !(*_pcCpu).m_fsState.bBoundaryCrossed ) {
					++ui16BaseHighPlus1;
				}
				ui16Value = ui16ValueReg & ui16BaseHighPlus1;
			}
			
			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui8Address[0] | (ui16AddrHigh << 8), ui16Value );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "\t" );
			lsn::DebugA( std::format( "AddrHigh = BaseHigh = Address.H.\r\n\t\t"
				"ValueReg = A & X.\r\n\t\t"
				"If BoundaryCrossed: AddrHigh &= ValueReg.\r\n\t\t"
				"Else: BaseHigh++.\r\n\t\t"
				"If RDY went low: Val = ValueReg.\r\n\t\t"
				"Else: Val = ValueReg & BaseHigh.\r\n\t\t"
				"Write to (Address.L | (AddrHigh << 8))\tWrite Val." ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			uint16_t ui16AddrHigh = (*_pcCpu).m_fsState.ui8Pointer[1];
			
			uint16_t ui16ValueReg = (*_pcCpu).m_fsState.rRegs.ui8A & (*_pcCpu).m_fsState.rRegs.ui8X;
			
			if ( (*_pcCpu).m_fsState.bBoundaryCrossed ) {
				ui16AddrHigh &= ui16ValueReg;
			}
			
			uint16_t ui16Value;
			if ( (*_pcCpu).m_ui8RdyOffCnt == _uRdyCnt + 1 ) {
				ui16Value = ui16ValueReg;
			}
			else {
				uint16_t ui16BaseHighPlus1 = (*_pcCpu).m_fsState.ui8Pointer[1];
				if ( !(*_pcCpu).m_fsState.bBoundaryCrossed ) {
					++ui16BaseHighPlus1;
				}
				ui16Value = ui16ValueReg & ui16BaseHighPlus1;
			}
			
			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui8Pointer[0] | (ui16AddrHigh << 8), ui16Value );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "\t" );
			lsn::DebugA( std::format( "AddrHigh = BaseHigh = Pointer.H.\r\n\t\t"
				"ValueReg = A & X.\r\n\t\t"
				"If BoundaryCrossed: AddrHigh &= ValueReg.\r\n\t\t"
				"Else: BaseHigh++.\r\n\t\t"
				"If RDY went low: Val = ValueReg.\r\n\t\t"
				"Else: Val = ValueReg & BaseHigh.\r\n\t\t"
				"Write to (Pointer.L | (AddrHigh << 8))\tWrite Val." ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC
		}

		/* Stores A AND X AND (high-byte of addr. + 1) at addr.

		Known behaviors.  H is the high byte of the base address + 1.
		1:	Val = A & X & H;			on a page crossing, the high byte of the address is H & A & X.  (Implemented and documented.)
		2:	Val = A & (X | MAGIC) & H;	on a page crossing, the high byte of the address is H & X.
		3:	Val = A & (X | MAGIC) & H;	on a page crossing, the high byte of the address is H & (X | MAGIC2).  (MAGIC2 is a different constant.)
		4:	Val = A & H;				on a page crossing, the high byte of the address is H & (A | X).
		MAGIC differs between chips ($00, $F5, $F9, $FA, and $FF have been seen).
		In all of them, if a DMA halts the CPU on the dummy read before the write (RDY low 2 cycles before the write), "& H" is dropped
		from Val.  The high byte of the address is still ANDed on a page crossing.
		*/

		LSN_FINISH_INST( true );

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Illegal. Puts A & X into SP; stores A & X & (high-byte of address + 1) at the address.
	 *
	 * \tparam _bToAddr If true, the target is m_fsState.ui16Address, otherwise m_fsState.ui16Pointer.
	 * \tparam _uRdyCnt The value m_ui8RdyOffCnt has on the write cycle when no DMA interrupted the instruction.
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr, unsigned _uRdyCnt>
	void CCpu6502::Shs_Phi2( CCpu6502 * _pcCpu ) {
		(*_pcCpu).m_fsState.rRegs.ui8S = (*_pcCpu).m_fsState.rRegs.ui8A & (*_pcCpu).m_fsState.rRegs.ui8X;

		if constexpr ( _bToAddr ) {
			uint16_t ui16AddrHigh = (*_pcCpu).m_fsState.ui8Address[1];

			uint16_t ui16ValueReg = (*_pcCpu).m_fsState.rRegs.ui8A & (*_pcCpu).m_fsState.rRegs.ui8X;

			if ( (*_pcCpu).m_fsState.bBoundaryCrossed ) {
				ui16AddrHigh &= ui16ValueReg;
			}

			uint16_t ui16Value;
			if ( (*_pcCpu).m_ui8RdyOffCnt == _uRdyCnt + 1 ) {
				ui16Value = ui16ValueReg;
			}
			else {
				uint16_t ui16BaseHighPlus1 = (*_pcCpu).m_fsState.ui8Address[1];
				if ( !(*_pcCpu).m_fsState.bBoundaryCrossed ) {
					++ui16BaseHighPlus1;
				}
				ui16Value = ui16ValueReg & ui16BaseHighPlus1;
			}

			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui8Address[0] | (ui16AddrHigh << 8), ui16Value );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "\t" );
			lsn::DebugA( std::format( "S = A & X.\r\n\t\t"
				"AddrHigh = BaseHigh = Address.H.\r\n\t\t"
				"ValueReg = A & X.\r\n\t\t"
				"If BoundaryCrossed: AddrHigh &= ValueReg.\r\n\t\t"
				"Else: BaseHigh++.\r\n\t\t"
				"If RDY went low: Val = ValueReg.\r\n\t\t"
				"Else: Val = ValueReg & BaseHigh.\r\n\t\t"
				"Write to (Address.L | (AddrHigh << 8))\tWrite Val." ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			uint16_t ui16AddrHigh = (*_pcCpu).m_fsState.ui8Pointer[1];

			uint16_t ui16ValueReg = (*_pcCpu).m_fsState.rRegs.ui8A & (*_pcCpu).m_fsState.rRegs.ui8X;

			if ( (*_pcCpu).m_fsState.bBoundaryCrossed ) {
				ui16AddrHigh &= ui16ValueReg;
			}

			uint16_t ui16Value;
			if ( (*_pcCpu).m_ui8RdyOffCnt == _uRdyCnt + 1 ) {
				ui16Value = ui16ValueReg;
			}
			else {
				uint16_t ui16BaseHighPlus1 = (*_pcCpu).m_fsState.ui8Pointer[1];
				if ( !(*_pcCpu).m_fsState.bBoundaryCrossed ) {
					++ui16BaseHighPlus1;
				}
				ui16Value = ui16ValueReg & ui16BaseHighPlus1;
			}

			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui8Pointer[0] | (ui16AddrHigh << 8), ui16Value );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "\t" );
			lsn::DebugA( std::format( "S = A & X.\r\n\t\t"
				"AddrHigh = BaseHigh = Pointer.H.\r\n\t\t"
				"ValueReg = A & X.\r\n\t\t"
				"If BoundaryCrossed: AddrHigh &= ValueReg.\r\n\t\t"
				"Else: BaseHigh++.\r\n\t\t"
				"If RDY went low: Val = ValueReg.\r\n\t\t"
				"Else: Val = ValueReg & BaseHigh.\r\n\t\t"
				"Write to (Pointer.L | (AddrHigh << 8))\tWrite Val." ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC
		}

		/* Puts A AND X in SP and stores A AND X AND (high-byte of addr. + 1) at addr.  S = A & X in every behavior below.

		Known behaviors.  H is the high byte of the base address + 1.
		1:	Val = A & X & H;			on a page crossing, the high byte of the address is H & A & X.  (Implemented and documented.)
		2:	Val = A & (X | MAGIC) & H;	on a page crossing, the high byte of the address is H & X.
		3:	Val = A & (X | MAGIC) & H;	on a page crossing, the high byte of the address is H & (X | MAGIC2).  (MAGIC2 is a different constant.)
		4:	Val = A & H;				on a page crossing, the high byte of the address is H & (A | X).
		MAGIC differs between chips ($00, $F5, $F9, $FA, and $FF have been seen).
		In all of them, if a DMA halts the CPU on the dummy read before the write (RDY low 2 cycles before the write), "& H" is dropped
		from Val.  The high byte of the address is still ANDed on a page crossing.
		*/

		LSN_FINISH_INST( true );

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Illegal. Stores X & (high-byte of address + 1) at the address.
	 *
	 * \tparam _bToAddr If true, the target is m_fsState.ui16Address, otherwise m_fsState.ui16Pointer.
	 * \tparam _uRdyCnt The value m_ui8RdyOffCnt has on the write cycle when no DMA interrupted the instruction.
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr, unsigned _uRdyCnt>
	void CCpu6502::Shx_Phi2( CCpu6502 * _pcCpu ) {
		if constexpr ( _bToAddr ) {
			uint16_t ui16AddrHigh = (*_pcCpu).m_fsState.ui8Address[1];

			uint16_t ui16ValueReg = (*_pcCpu).m_fsState.rRegs.ui8X;

			if ( (*_pcCpu).m_fsState.bBoundaryCrossed ) {
				ui16AddrHigh &= ui16ValueReg;
			}

			uint16_t ui16Value;
			if ( (*_pcCpu).m_ui8RdyOffCnt == _uRdyCnt + 1 ) {
				ui16Value = ui16ValueReg;
			}
			else {
				uint16_t ui16BaseHighPlus1 = (*_pcCpu).m_fsState.ui8Address[1];
				if ( !(*_pcCpu).m_fsState.bBoundaryCrossed ) {
					++ui16BaseHighPlus1;
				}
				ui16Value = ui16ValueReg & ui16BaseHighPlus1;
			}

			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui8Address[0] | (ui16AddrHigh << 8), ui16Value );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "\t" );
			lsn::DebugA( std::format( "AddrHigh = BaseHigh = Address.H.\r\n\t\t"
				"ValueReg = X.\r\n\t\t"
				"If BoundaryCrossed: AddrHigh &= ValueReg.\r\n\t\t"
				"Else: BaseHigh++.\r\n\t\t"
				"If RDY went low: Val = ValueReg.\r\n\t\t"
				"Else: Val = ValueReg & BaseHigh.\r\n\t\t"
				"Write to (Address.L | (AddrHigh << 8))\tWrite Val." ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			uint16_t ui16AddrHigh = (*_pcCpu).m_fsState.ui8Pointer[1];

			uint16_t ui16ValueReg = (*_pcCpu).m_fsState.rRegs.ui8X;

			if ( (*_pcCpu).m_fsState.bBoundaryCrossed ) {
				ui16AddrHigh &= ui16ValueReg;
			}

			uint16_t ui16Value;
			if ( (*_pcCpu).m_ui8RdyOffCnt == _uRdyCnt + 1 ) {
				ui16Value = ui16ValueReg;
			}
			else {
				uint16_t ui16BaseHighPlus1 = (*_pcCpu).m_fsState.ui8Pointer[1];
				if ( !(*_pcCpu).m_fsState.bBoundaryCrossed ) {
					++ui16BaseHighPlus1;
				}
				ui16Value = ui16ValueReg & ui16BaseHighPlus1;
			}

			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui8Pointer[0] | (ui16AddrHigh << 8), ui16Value );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "\t" );
			lsn::DebugA( std::format( "AddrHigh = BaseHigh = Pointer.H.\r\n\t\t"
				"ValueReg = X.\r\n\t\t"
				"If BoundaryCrossed: AddrHigh &= ValueReg.\r\n\t\t"
				"Else: BaseHigh++.\r\n\t\t"
				"If RDY went low: Val = ValueReg.\r\n\t\t"
				"Else: Val = ValueReg & BaseHigh.\r\n\t\t"
				"Write to (Pointer.L | (AddrHigh << 8))\tWrite Val." ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC
		}

		/* Stores X AND (high-byte of addr. + 1) at addr.  H is the high byte of the base address + 1.
		Val = X & H; on a page crossing, the high byte of the address is H & X.  No other behaviors are known.
		If a DMA halts the CPU on the dummy read before the write (RDY low 2 cycles before the write), "& H" is dropped from Val (SHX
		becomes STX).  The high byte of the address is still ANDed on a page crossing.
		*/

		LSN_FINISH_INST( true );

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Illegal. Stores Y & (high-byte of address + 1) at the address.
	 *
	 * \tparam _bToAddr If true, the target is m_fsState.ui16Address, otherwise m_fsState.ui16Pointer.
	 * \tparam _uRdyCnt The value m_ui8RdyOffCnt has on the write cycle when no DMA interrupted the instruction.
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr, unsigned _uRdyCnt>
	void CCpu6502::Shy_Phi2( CCpu6502 * _pcCpu ) {
		if constexpr ( _bToAddr ) {
			uint16_t ui16AddrHigh = (*_pcCpu).m_fsState.ui8Address[1];

			uint16_t ui16ValueReg = (*_pcCpu).m_fsState.rRegs.ui8Y;

			if ( (*_pcCpu).m_fsState.bBoundaryCrossed ) {
				ui16AddrHigh &= ui16ValueReg;
			}

			uint16_t ui16Value;
			if ( (*_pcCpu).m_ui8RdyOffCnt == _uRdyCnt + 1 ) {
				ui16Value = ui16ValueReg;
			}
			else {
				uint16_t ui16BaseHighPlus1 = (*_pcCpu).m_fsState.ui8Address[1];
				if ( !(*_pcCpu).m_fsState.bBoundaryCrossed ) {
					++ui16BaseHighPlus1;
				}
				ui16Value = ui16ValueReg & ui16BaseHighPlus1;
			}

			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui8Address[0] | (ui16AddrHigh << 8), ui16Value );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "\t" );
			lsn::DebugA( std::format( "AddrHigh = BaseHigh = Address.H.\r\n\t\t"
				"ValueReg = Y.\r\n\t\t"
				"If BoundaryCrossed: AddrHigh &= ValueReg.\r\n\t\t"
				"Else: BaseHigh++.\r\n\t\t"
				"If RDY went low: Val = ValueReg.\r\n\t\t"
				"Else: Val = ValueReg & BaseHigh.\r\n\t\t"
				"Write to (Address.L | (AddrHigh << 8))\tWrite Val." ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			uint16_t ui16AddrHigh = (*_pcCpu).m_fsState.ui8Pointer[1];

			uint16_t ui16ValueReg = (*_pcCpu).m_fsState.rRegs.ui8Y;

			if ( (*_pcCpu).m_fsState.bBoundaryCrossed ) {
				ui16AddrHigh &= ui16ValueReg;
			}

			uint16_t ui16Value;
			if ( (*_pcCpu).m_ui8RdyOffCnt == _uRdyCnt + 1 ) {
				ui16Value = ui16ValueReg;
			}
			else {
				uint16_t ui16BaseHighPlus1 = (*_pcCpu).m_fsState.ui8Pointer[1];
				if ( !(*_pcCpu).m_fsState.bBoundaryCrossed ) {
					++ui16BaseHighPlus1;
				}
				ui16Value = ui16ValueReg & ui16BaseHighPlus1;
			}

			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui8Pointer[0] | (ui16AddrHigh << 8), ui16Value );
#ifdef LSN_CYCLES_DOC
			lsn::DebugA( "\t" );
			lsn::DebugA( std::format( "AddrHigh = BaseHigh = Pointer.H.\r\n\t\t"
				"ValueReg = Y.\r\n\t\t"
				"If BoundaryCrossed: AddrHigh &= ValueReg.\r\n\t\t"
				"Else: BaseHigh++.\r\n\t\t"
				"If RDY went low: Val = ValueReg.\r\n\t\t"
				"Else: Val = ValueReg & BaseHigh.\r\n\t\t"
				"Write to (Pointer.L | (AddrHigh << 8))\tWrite Val." ).c_str() );
#endif	// #ifdef LSN_CYCLES_DOC
		}

		/* Stores Y AND (high-byte of addr. + 1) at addr.  H is the high byte of the base address + 1.
		Val = Y & H; on a page crossing, the high byte of the address is H & Y.  No other behaviors are known.
		If a DMA halts the CPU on the dummy read before the write (RDY low 2 cycles before the write), "& H" is dropped from Val (SHY
		becomes STY).  The high byte of the address is still ANDed on a page crossing.
		*/

		LSN_FINISH_INST( true );

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Performs OP = (OP << 1); A = A | (OP).  Sets flags C, N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Slo( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( false );

		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & 0x80) != 0 );
		(*_pcCpu).m_fsState.ui8Operand <<= 1;
		(*_pcCpu).m_fsState.rRegs.ui8A |= (*_pcCpu).m_fsState.ui8Operand;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "C flag = (Operand & $80).\r\n\t\t"
			"Operand <<= 1.\r\n\t\t"
			"A |= Operand.\r\n\t\t"
			"N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Performs OP = (OP >> 1); A = A ^ (OP).  Sets flags C, N and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Sre( CCpu6502 * _pcCpu ) {
		LSN_INSTR_START_PHI1( false );

		lsn::SetBit<C()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.ui8Operand & 0x01) != 0 );
		(*_pcCpu).m_fsState.ui8Operand >>= 1;
		(*_pcCpu).m_fsState.rRegs.ui8A ^= (*_pcCpu).m_fsState.ui8Operand;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "C flag = (Operand & $01).\r\n\t\t"
			"Operand >>= 1.\r\n\t\t"
			"A ^= Operand.\r\n\t\t"
			"N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC

		LSN_NEXT_FUNCTION;

		LSN_INSTR_END_PHI1;
	}

	/**
	 * Copies A into X.  Sets flags N, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Tax_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8X = (*_pcCpu).m_fsState.rRegs.ui8A;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8X & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8X );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "X = A. N flag = (X & $80), Z flag = !X." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Copies A into Y.  Sets flags N, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Tay_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8Y = (*_pcCpu).m_fsState.rRegs.ui8A;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8Y & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8Y );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "Y = A. N flag = (Y & $80), Y flag = !X." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Copies S into X.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Tsx_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8X = (*_pcCpu).m_fsState.rRegs.ui8S;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8X & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8X );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "X = S. N flag = (X & $80), Z flag = !X." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Copies X into A.  Sets flags N, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Txa_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8A = (*_pcCpu).m_fsState.rRegs.ui8X;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "A = X. N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Copies Y into A.  Sets flags N, and Z.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Tya_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8A = (*_pcCpu).m_fsState.rRegs.ui8Y;

		lsn::SetBit<N()>( (*_pcCpu).m_fsState.rRegs.ui8Status, ((*_pcCpu).m_fsState.rRegs.ui8A & 0x80) != 0 );
		lsn::SetBit<Z()>( (*_pcCpu).m_fsState.rRegs.ui8Status, !(*_pcCpu).m_fsState.rRegs.ui8A );

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "A = Y. N flag = (A & $80), Z flag = !A." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Copies X into S.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	void CCpu6502::Txs_BeginInst( CCpu6502 * _pcCpu ) {
		CCpu6502::BeginInst( _pcCpu );

		(*_pcCpu).m_fsState.rRegs.ui8S = (*_pcCpu).m_fsState.rRegs.ui8X;

#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "\t" );
		lsn::DebugA( "S = X." );
#endif	// #ifdef LSN_CYCLES_DOC
	}

	/**
	 * Writes A to either m_fsState.ui16Pointer or m_fsState.ui16Address.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr>
	void CCpu6502::Write_A_To_AddrOrPtr_Phi2( CCpu6502 * _pcCpu ) {
		if constexpr ( _bToAddr ) {
			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui16Address, (*_pcCpu).m_fsState.rRegs.ui8A );
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Write to Address\t" );
		lsn::DebugA( "Write A." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui16Pointer, (*_pcCpu).m_fsState.rRegs.ui8A );
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Write to Pointer\t" );
		lsn::DebugA( "Write A." );
#endif	// #ifdef LSN_CYCLES_DOC
		}



		LSN_FINISH_INST( true );

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Writes m_fsState.ui8Operand to either m_fsState.ui16Pointer or m_fsState.ui16Address.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr, bool _bEndInstr>
	void CCpu6502::Write_Operand_To_AddrOrPtr_Phi2( CCpu6502 * _pcCpu ) {
		if constexpr ( _bToAddr ) {
			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui16Address, (*_pcCpu).m_fsState.ui8Operand );
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Write to Address\t" );
		lsn::DebugA( "Write Operand." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui16Pointer, (*_pcCpu).m_fsState.ui8Operand );
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Write to Pointer\t" );
		lsn::DebugA( "Write Operand." );
#endif	// #ifdef LSN_CYCLES_DOC
		}

		if constexpr ( _bEndInstr ) {
			LSN_FINISH_INST( true );
		}
		else {
			LSN_NEXT_FUNCTION;
		}

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Writes X to either m_fsState.ui16Pointer or m_fsState.ui16Address.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr>
	void CCpu6502::Write_X_To_AddrOrPtr_Phi2( CCpu6502 * _pcCpu ) {
		if constexpr ( _bToAddr ) {
			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui16Address, (*_pcCpu).m_fsState.rRegs.ui8X );
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Write to Address\t" );
		lsn::DebugA( "Write X." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui16Pointer, (*_pcCpu).m_fsState.rRegs.ui8X );
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Write to Pointer\t" );
		lsn::DebugA( "Write X." );
#endif	// #ifdef LSN_CYCLES_DOC
		}

		LSN_FINISH_INST( true );

		LSN_INSTR_END_PHI2;
	}

	/**
	 * Writes Y to either m_fsState.ui16Pointer or m_fsState.ui16Address.
	 *
	 * \param _pcCpu A pointer to the CCpu6502 instance.
	 */
	template <bool _bToAddr>
	void CCpu6502::Write_Y_To_AddrOrPtr_Phi2( CCpu6502 * _pcCpu ) {
		if constexpr ( _bToAddr ) {
			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui16Address, (*_pcCpu).m_fsState.rRegs.ui8Y );
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Write to Address\t" );
		lsn::DebugA( "Write Y." );
#endif	// #ifdef LSN_CYCLES_DOC
		}
		else {
			LSN_INSTR_START_PHI2_WRITE( (*_pcCpu).m_fsState.ui16Pointer, (*_pcCpu).m_fsState.rRegs.ui8Y );
#ifdef LSN_CYCLES_DOC
		lsn::DebugA( "Write to Pointer\t" );
		lsn::DebugA( "Write Y." );
#endif	// #ifdef LSN_CYCLES_DOC
		}

		LSN_FINISH_INST( true );

		LSN_INSTR_END_PHI2;
	}

}	// namespace lsn
