/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Evaluates the text of edit boxes as expressions (as lsw::CWidget::GetTextAs*Expression() does on Windows), so that
 *	every number in the macOS and Linux front ends can be entered as an expression such as "7*9".
 */

#include "LSNPortableExpression.h"

#include <EEExpEval.h>
#include <EEExpEvalContainer.h>
#include <EEExpEvalLexer.h>
#include <Gen/EEExpEvalParser.h>
#include <Object/EEVector.h>
#include <PreProc/EEPreProc.h>

#include <cmath>
#include <memory>
#include <sstream>

namespace lsn {

	namespace {

		/**
		 * Parses and resolves text as an expression (as lsw::CExpression::SetExpression() and lsw::CWidget::GetTextAsExpression() do on
		 *	Windows, with numbers treated as decimal).
		 *
		 * \param _sText The UTF-8 text.
		 * \param _rResult Receives the result.
		 * \param _upContainer Receives the container, which owns any object in the result.
		 * \return Returns true if the text was parsed and resolved.
		 */
		bool													Evaluate( const std::string &_sText, ee::CExpEvalContainer::EE_RESULT &_rResult,
			std::unique_ptr<ee::CExpEvalContainer> &_upContainer ) {
			if ( _sText.find_first_not_of( " \t\r\n" ) == std::string::npos ) { return false; }
			try {
				std::string sPreProc;
				ee::CPreProc::EE_MACROS mMacros;
				ee::CPreProc::PreProcessFile( _sText, sPreProc, mMacros );
				std::istringstream sStream( sPreProc );
				std::unique_ptr<ee::CExpEvalLexer> upLexer = std::make_unique<ee::CExpEvalLexer>( &sStream );
				_upContainer = std::make_unique<ee::CExpEvalContainer>( upLexer.get() );
				std::unique_ptr<ee::CExpEvalParser> upParser = std::make_unique<ee::CExpEvalParser>( upLexer.get(), _upContainer.get() );
				upLexer->SetContainer( (*_upContainer) );
				_upContainer->SetTreatAsHex( false );
				int iRet = 1;
				try {
					iRet = upParser->parse();
					_upContainer->Parsed();
				}
				catch ( const std::bad_alloc & ) { return false; }
				catch ( ee::CExpEvalContainer::EE_ERROR_CODES ) { return false; }
				if ( iRet != 0 ) { return false; }
				return _upContainer->Resolve( _rResult );
			}
			catch ( ... ) { return false; }
		}

		/**
		 * Evaluates text as an expression with a numeric result of a given type.
		 *
		 * \param _sText The UTF-8 text.
		 * \param _ncType The type to which to convert the result.
		 * \param _rResult Receives the converted result.
		 * \return Returns true if the text is a valid expression with a numeric result.
		 */
		bool													EvaluateAs( const std::string &_sText, ee::EE_NUM_CONSTANTS _ncType, ee::CExpEvalContainer::EE_RESULT &_rResult ) {
			std::unique_ptr<ee::CExpEvalContainer> upContainer;
			if ( !Evaluate( _sText, _rResult, upContainer ) ) { return false; }
			if ( _rResult.ncType == ee::EE_NC_OBJECT ) { return false; }
			_rResult = ee::CExpEvalContainer::ConvertResult( _rResult, _ncType );
			return _rResult.ncType == _ncType;
		}

		/**
		 * Evaluates text as an expression whose result is a number or a vector of numbers.
		 *
		 * \param _sText The UTF-8 text.
		 * \param _vResult Receives the values.
		 * \return Returns true if the result can be converted to the type of the values.
		 */
		template <typename _tType>
		bool													EvaluateArray( const std::string &_sText, std::vector<_tType> &_vResult ) {
			try {
				_vResult.clear();
				ee::CExpEvalContainer::EE_RESULT rRes;
				std::unique_ptr<ee::CExpEvalContainer> upContainer;
				if ( !Evaluate( _sText, rRes, upContainer ) ) { return false; }
				if ( rRes.ncType == ee::EE_NC_OBJECT ) {
					ee::CObject * poObj = rRes.u.poObj;
					if ( poObj && (poObj->Type() & ee::CObject::EE_BIT_VECTOR) ) {
						return static_cast<ee::CVector *>(poObj)->ToPrimitiveArray<_tType, ee::EE_NC_FLOATING>( _vResult );
					}
					return false;
				}
				rRes = ee::CExpEvalContainer::ConvertResult( rRes, ee::EE_NC_FLOATING );
				if ( rRes.ncType != ee::EE_NC_FLOATING ) { return false; }
				_vResult.push_back( _tType( rRes.u.dVal ) );
				return true;
			}
			catch ( ... ) { return false; }
		}

	}	// namespace

	// == Functions.
	/**
	 * Evaluates text as an expression with a numeric result, converted to a double.
	 *
	 * \param _sText The UTF-8 text to evaluate.
	 * \param _dResult Receives the result.
	 * \return Returns true if the text is a valid expression with a numeric result.
	 */
	bool CPortableExpression::AsDouble( const std::string &_sText, double &_dResult ) {
		ee::CExpEvalContainer::EE_RESULT rRes;
		if ( !EvaluateAs( _sText, ee::EE_NC_FLOATING, rRes ) ) { return false; }
		_dResult = rRes.u.dVal;
		return true;
	}

	/**
	 * Evaluates text as an expression with a numeric result, converted to a signed 64-bit integer.
	 *
	 * \param _sText The UTF-8 text to evaluate.
	 * \param _i64Result Receives the result.
	 * \return Returns true if the text is a valid expression with a numeric result.
	 */
	bool CPortableExpression::AsInt64( const std::string &_sText, int64_t &_i64Result ) {
		ee::CExpEvalContainer::EE_RESULT rRes;
		if ( !EvaluateAs( _sText, ee::EE_NC_SIGNED, rRes ) ) { return false; }
		_i64Result = rRes.u.i64Val;
		return true;
	}

	/**
	 * Evaluates text as an expression with a numeric result, converted to an unsigned 64-bit integer.
	 *
	 * \param _sText The UTF-8 text to evaluate.
	 * \param _ui64Result Receives the result.
	 * \return Returns true if the text is a valid expression with a numeric result.
	 */
	bool CPortableExpression::AsUInt64( const std::string &_sText, uint64_t &_ui64Result ) {
		ee::CExpEvalContainer::EE_RESULT rRes;
		if ( !EvaluateAs( _sText, ee::EE_NC_UNSIGNED, rRes ) ) { return false; }
		_ui64Result = rRes.u.ui64Val;
		return true;
	}

	/**
	 * Evaluates text as an expression whose result is a number or a vector of numbers (such as "{60000,1001}"), converted to doubles.
	 *
	 * \param _sText The UTF-8 text to evaluate.
	 * \param _vResult Receives the values (1 for a number).
	 * \return Returns true if the text is a valid expression whose result can be converted to doubles.
	 */
	bool CPortableExpression::AsDoubles( const std::string &_sText, std::vector<double> &_vResult ) {
		return EvaluateArray( _sText, _vResult );
	}

	/**
	 * Evaluates text as an expression whose result is a number or a vector of numbers, converted to floats.
	 *
	 * \param _sText The UTF-8 text to evaluate.
	 * \param _vResult Receives the values (1 for a number).
	 * \return Returns true if the text is a valid expression whose result can be converted to floats.
	 */
	bool CPortableExpression::AsFloats( const std::string &_sText, std::vector<float> &_vResult ) {
		return EvaluateArray( _sText, _vResult );
	}

}	// namespace lsn
