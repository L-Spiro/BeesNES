/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: A pool of worker threads that runs parallel loops, handing out chunks of work dynamically so that faster cores (Apple
 *	performance cores, for example) take more of it.
 */

#include "LSNThreadPool.h"
#include "LSNScopedNoSubnormals.h"

#include <algorithm>

#ifdef __APPLE__
#include <pthread/qos.h>
#endif	// #ifdef __APPLE__

namespace lsn {

	CThreadPool::CThreadPool() :
		m_aNext( 0 ) {
	}
	CThreadPool::~CThreadPool() {
		StopThreads();
	}

	// == Functions.
	/**
	 * Sets the number of worker threads (the calling thread also works, so the loop runs on 1 more thread than this).
	 *
	 * \param _sThreads The number of worker threads.
	 */
	void CThreadPool::SetThreadCount( size_t _sThreads ) {
		std::lock_guard<std::mutex> lgFor( m_mFor );
		if ( _sThreads == m_vThreads.size() ) { return; }
		StopThreads();
		m_bStop = false;
		for ( size_t I = 0; I < _sThreads; ++I ) {
			try {
				m_vThreads.emplace_back( &CThreadPool::WorkerThread, this, I + 1 );
			}
			catch ( ... ) { break; }
		}
	}

	/**
	 * Runs a loop over [0, _sTotal) in chunks of _sGrain on the workers and the calling thread, returning when it is done.  Calls are
	 *	serialized.
	 *
	 * \param _sTotal The number of items.
	 * \param _sGrain The number of items per chunk.
	 * \param _fFunc The loop body.
	 */
	void CThreadPool::For( size_t _sTotal, size_t _sGrain, const PfFunc &_fFunc ) {
		if LSN_UNLIKELY( !_sTotal ) { return; }
		_sGrain = std::max<size_t>( _sGrain, 1 );
		std::lock_guard<std::mutex> lgFor( m_mFor );
		if LSN_UNLIKELY( m_vThreads.empty() || _sTotal <= _sGrain ) {
			_fFunc( 0, _sTotal, 0 );
			return;
		}
		{
			std::lock_guard<std::mutex> lgJob( m_mJob );
			m_pfFunc = &_fFunc;
			m_sTotal = _sTotal;
			m_sGrain = _sGrain;
			m_aNext.store( 0, std::memory_order_relaxed );
			m_sBusy = m_vThreads.size();
			++m_ui64Job;
		}
		m_cvGo.notify_all();
		Work( 0 );
		std::unique_lock<std::mutex> ulJob( m_mJob );
		m_cvDone.wait( ulJob, [this]() { return m_sBusy == 0; } );
		m_pfFunc = nullptr;
	}

	/**
	 * Gets the shared pool (sized for the CPU on first use:  1 thread fewer than the hardware threads, leaving 1 for emulation).
	 *
	 * \return Returns the shared pool.
	 */
	CThreadPool & CThreadPool::Shared() {
		static CThreadPool tpPool;
		static std::once_flag ofOnce;
		std::call_once( ofOnce, []() { tpPool.SetThreadCount( DefaultWorkers() ); } );
		return tpPool;
	}

	/**
	 * Gets the number of worker threads to use on this CPU (1 fewer than the hardware threads, less the calling thread).
	 *
	 * \return Returns the suggested number of worker threads.
	 */
	size_t CThreadPool::DefaultWorkers() {
		const size_t sHw = std::thread::hardware_concurrency();
		return sHw > 2 ? (sHw - 2) : 1;
	}

	/**
	 * Stops and joins the worker threads.
	 */
	void CThreadPool::StopThreads() {
		{
			std::lock_guard<std::mutex> lgJob( m_mJob );
			m_bStop = true;
		}
		m_cvGo.notify_all();
		for ( auto & tThis : m_vThreads ) {
			if ( tThis.joinable() ) { tThis.join(); }
		}
		m_vThreads.clear();
	}

	/**
	 * Takes chunks of the current job until none are left.
	 *
	 * \param _sThreadIdx The thread index.
	 */
	void CThreadPool::Work( size_t _sThreadIdx ) {
		for ( ;; ) {
			const size_t sStart = m_aNext.fetch_add( m_sGrain, std::memory_order_relaxed );
			if ( sStart >= m_sTotal ) { break; }
			(*m_pfFunc)( sStart, std::min( sStart + m_sGrain, m_sTotal ), _sThreadIdx );
		}
	}

	/**
	 * The worker thread.
	 *
	 * \param _sThreadIdx The thread index (1 and up).
	 */
	void CThreadPool::WorkerThread( size_t _sThreadIdx ) {
#ifdef __APPLE__
		::pthread_set_qos_class_self_np( QOS_CLASS_USER_INTERACTIVE, 0 );
#endif	// #ifdef __APPLE__
		lsn::CScopedNoSubnormals snsNoSubnormals;
		uint64_t ui64Last = 0;
		for ( ;; ) {
			{
				std::unique_lock<std::mutex> ulJob( m_mJob );
				m_cvGo.wait( ulJob, [&]() { return m_bStop || m_ui64Job != ui64Last; } );
				if ( m_bStop ) { break; }
				ui64Last = m_ui64Job;
			}
			Work( _sThreadIdx );
			{
				std::lock_guard<std::mutex> lgJob( m_mJob );
				if ( --m_sBusy == 0 ) { m_cvDone.notify_one(); }
			}
		}
	}

}	// namespace lsn
