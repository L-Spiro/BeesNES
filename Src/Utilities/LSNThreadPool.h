/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: A pool of worker threads that runs parallel loops, handing out chunks of work dynamically so that faster cores (Apple
 *	performance cores, for example) take more of it.
 */


#pragma once

#include "../LSNLSpiroNes.h"

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace lsn {

	/**
	 * Class CThreadPool
	 * \brief A pool of worker threads that runs parallel loops.
	 *
	 * Description: A pool of worker threads that runs parallel loops, handing out chunks of work dynamically so that faster cores (Apple
	 *	performance cores, for example) take more of it.
	 */
	class CThreadPool {
	public :
		CThreadPool();
		~CThreadPool();


		// == Types.
		/** The loop body:  ( first index, end index, thread index [0 = the calling thread] ). */
		typedef std::function<void ( size_t, size_t, size_t )>
															PfFunc;


		// == Functions.
		/**
		 * Sets the number of worker threads (the calling thread also works, so the loop runs on 1 more thread than this).
		 *
		 * \param _sThreads The number of worker threads.
		 */
		void												SetThreadCount( size_t _sThreads );

		/**
		 * Gets the number of worker threads.
		 *
		 * \return Returns the number of worker threads.
		 */
		inline size_t										ThreadCount() const { return m_vThreads.size(); }

		/**
		 * Runs a loop over [0, _sTotal) in chunks of _sGrain on the workers and the calling thread, returning when it is done.  Calls are
		 *	serialized.
		 *
		 * \param _sTotal The number of items.
		 * \param _sGrain The number of items per chunk.
		 * \param _fFunc The loop body.
		 */
		void												For( size_t _sTotal, size_t _sGrain, const PfFunc &_fFunc );

		/**
		 * Gets the shared pool (sized for the CPU on first use:  1 thread fewer than the hardware threads, leaving 1 for emulation).
		 *
		 * \return Returns the shared pool.
		 */
		static CThreadPool &								Shared();

		/**
		 * Gets the number of worker threads to use on this CPU (1 fewer than the hardware threads, less the calling thread).
		 *
		 * \return Returns the suggested number of worker threads.
		 */
		static size_t										DefaultWorkers();


	protected :
		// == Members.
		/** The worker threads. */
		std::vector<std::thread>							m_vThreads;
		/** Serializes For(). */
		std::mutex											m_mFor;
		/** Guards the job state. */
		std::mutex											m_mJob;
		/** Wakes the workers. */
		std::condition_variable								m_cvGo;
		/** Wakes the calling thread. */
		std::condition_variable								m_cvDone;
		/** The current loop body. */
		const PfFunc *										m_pfFunc = nullptr;
		/** The number of items. */
		size_t												m_sTotal = 0;
		/** The number of items per chunk. */
		size_t												m_sGrain = 1;
		/** The next item to hand out. */
		std::atomic<size_t>									m_aNext;
		/** The number of workers still running the job. */
		size_t												m_sBusy = 0;
		/** The job counter. */
		uint64_t											m_ui64Job = 0;
		/** Tells the workers to exit. */
		bool												m_bStop = false;


		// == Functions.
		/**
		 * Stops and joins the worker threads.
		 */
		void												StopThreads();

		/**
		 * Takes chunks of the current job until none are left.
		 *
		 * \param _sThreadIdx The thread index.
		 */
		void												Work( size_t _sThreadIdx );

		/**
		 * The worker thread.
		 *
		 * \param _sThreadIdx The thread index (1 and up).
		 */
		void												WorkerThread( size_t _sThreadIdx );
	};

}	// namespace lsn
