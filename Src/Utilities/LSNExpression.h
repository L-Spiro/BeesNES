/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Evaluates text as expressions (as lsw::CWidget::GetTextAs*Expression() does on Windows) for code that has no
 *	lsw::CWidget:  the shared option fields and the macOS and Linux front ends, where every number can be entered as an expression such
 *	as "7*9".
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace lsn {

	/**
	 * Class CExpression
	 * \brief Evaluates text as expressions.
	 *
	 * Description: Evaluates text as expressions (as lsw::CWidget::GetTextAs*Expression() does on Windows) for code that has no
	 *	lsw::CWidget:  the shared option fields and the macOS and Linux front ends, where every number can be entered as an expression
	 *	such as "7*9".
	 */
	class CExpression {
	public :
		// == Functions.
		/**
		 * Evaluates text as an expression with a numeric result, converted to a double.
		 *
		 * \param _sText The UTF-8 text to evaluate.
		 * \param _dResult Receives the result.
		 * \return Returns true if the text is a valid expression with a numeric result.
		 */
		static bool												AsDouble( const std::string &_sText, double &_dResult );

		/**
		 * Evaluates text as an expression with a numeric result, converted to a signed 64-bit integer.
		 *
		 * \param _sText The UTF-8 text to evaluate.
		 * \param _i64Result Receives the result.
		 * \return Returns true if the text is a valid expression with a numeric result.
		 */
		static bool												AsInt64( const std::string &_sText, int64_t &_i64Result );

		/**
		 * Evaluates text as an expression with a numeric result, converted to an unsigned 64-bit integer.
		 *
		 * \param _sText The UTF-8 text to evaluate.
		 * \param _ui64Result Receives the result.
		 * \return Returns true if the text is a valid expression with a numeric result.
		 */
		static bool												AsUInt64( const std::string &_sText, uint64_t &_ui64Result );

		/**
		 * Evaluates text as an expression whose result is a number or a vector of numbers (such as "{60000,1001}"), converted to doubles.
		 *
		 * \param _sText The UTF-8 text to evaluate.
		 * \param _vResult Receives the values (1 for a number).
		 * \return Returns true if the text is a valid expression whose result can be converted to doubles.
		 */
		static bool												AsDoubles( const std::string &_sText, std::vector<double> &_vResult );

		/**
		 * Evaluates text as an expression whose result is a number or a vector of numbers, converted to floats.
		 *
		 * \param _sText The UTF-8 text to evaluate.
		 * \param _vResult Receives the values (1 for a number).
		 * \return Returns true if the text is a valid expression whose result can be converted to floats.
		 */
		static bool												AsFloats( const std::string &_sText, std::vector<float> &_vResult );
	};

}	// namespace lsn
