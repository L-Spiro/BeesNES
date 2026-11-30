/**
 * Copyright L. Spiro 2024
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The implementation of the OpenAL audio system.
 */


#pragma once

#include "../LSNLSpiroNes.h"

#ifdef LSN_OPENAL

#include "LSNAudioBase.h"
#include "OpenAL/LSNOpenAl.h"
#include "OpenAL/LSNOpenAlBuffer.h"
#include "OpenAL/LSNOpenAlContext.h"
#include "OpenAL/LSNOpenAlDevice.h"
#include "OpenAL/LSNOpenAlSource.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace lsn {

	/**
	 * Class CAudioOpenAl
	 * \brief The implementation of the OpenAL audio system.
	 *
	 * Description: The implementation of the OpenAL audio system.
	 */
	class CAudioOpenAl : public CAudioBase {
	public :
		// == Functions.
		/**
		 * Initializes audio.
		 * 
		 * \param _ui32Device The audio device to use.
		 * \return Returns true if initialization was successful.
		 **/
		virtual bool										InitializeAudio( uint32_t _ui32Device );

		/**
		 * Shuts down the audio.
		 * 
		 * \param _bForReals If true, the application is being closed so the device-polling thread(s) should close.
		 * \return Returns true if shutdown was successful.
		 **/
		virtual bool										ShutdownAudio( bool _bForReals = false );

		/**
		 * Gets the global OpenAL device.
		 * 
		 * \return Returns the global OpenAL device.
		 **/
		COpenAlDevice &										Device() { return m_oadDevice; }

		/**
		 * Gets the global OpenAL source.
		 * 
		 * \return Returns the global OpenAL source.
		 **/
		COpenAlSource &										Source() { return m_oasSource; }

		/**
		 * Called when emulation begins.  Resets the ring buffer of buckets.
		 **/
		virtual void										BeginEmulation();

		/**
		 * Gets a list of audio devices.
		 * 
		 * \return Returns a vector of strings listing the audio devices.
		 **/
		virtual std::vector<std::u16string>					GetAudioDevices();

		/**
		 * Gets all available audio formats and Hz.  The top byte contains the sample format while the bottom 3 bytes contain the Hz in 25ths.
		 * 
		 * \return Returns a vector of formats and Hz formatted such that the high 8 bits are the format index and the lower 24 bits are the Hz in units of 25.
		 **/
		virtual std::vector<uint32_t>						GetAudioFormatsAndHz();

		/**
		 * Determines if the device has been lost other otherwise requires a reset.
		 * 
		 * \return Returns true if the audio device has been lost.
		 **/
		inline bool											DeviceLost() const { return m_bDeviceLost; }

		/**
		 * Starts the background thread that continuously polls the audio device for disconnections.
		 */
		void												StartDeviceCheckThread() {
			if ( !m_bRunDeviceCheckThread ) {
				m_bRunDeviceCheckThread = true;
				m_bDeviceLost = false;
				m_tDeviceCheckThread = std::thread( &CAudioOpenAl::DeviceCheckLoop, this );
			}
		}

		/**
		 * Safely signals the background polling thread to stop and waits for it to finish.
		 * Should be called during application teardown.
		 */
		void												StopDeviceCheckThread() {
			if ( m_bRunDeviceCheckThread ) {
				{
					// Set under the mutex so that the wake-up cannot slip in between the thread's check and its wait.
					std::lock_guard<std::mutex> lgLock( m_mxDeviceCheckMutex );
					m_bRunDeviceCheckThread = false;
				}
				
				m_cvDeviceCheckCv.notify_all();
				
				if ( m_tDeviceCheckThread.joinable() ) {
					m_tDeviceCheckThread.join();
				}
			}
		}


	protected :
		// == Members.
		/** The primary OpenAL device. */
		COpenAlDevice										m_oadDevice;
		/** The context. */
		COpenAlContext										m_oacContext;
		/** For emulation purposes, we only have 1 source. */
		COpenAlSource										m_oasSource;
		/** The audio buffers. */
		COpenAlBuffer										m_oabBuffers[LSN_AUDIO_BUFFERS];
		/** The current output format. Flush to set (flushing copies from the "Next" value into this one). */
		ALenum												m_eFormat = AL_FORMAT_MONO16;

		/** The background thread responsible for polling the device status. */
		std::thread											m_tDeviceCheckThread;
		/** Atomic flag to signal the polling thread to continue running or shut down. */
		std::atomic<bool>									m_bRunDeviceCheckThread = false;
		/** Mutex used in conjunction with the condition variable for thread sleeping. */
		std::mutex											m_mxDeviceCheckMutex;
		/** Condition variable used to sleep the thread and instantly wake it on shutdown. */
		std::condition_variable								m_cvDeviceCheckCv;
		/** Atomic flag set to true by the background thread when the device is disconnected or the set of devices changes (a device is connected or disconnected, or the default device changes).  Consumed and reset by the audio thread, which then switches to the default device. */
		std::atomic<bool>									m_bDeviceLost = false;
		/** Set once the device, context, and source exist.  OpenAL is not called on the emulation thread until then. */
		std::atomic<bool>									m_bReady = false;
		/** The devices (default first) as of the last time a device was opened.  Guarded by m_mxDeviceCheckMutex. */
		std::vector<std::string>							m_vKnownDevices;
		/** The name of the device in use.  Guarded by m_mxDeviceCheckMutex. */
		std::string											m_sCurDeviceName;
		

		// == Functions.
		/**
		 * Applies pending changes.  Called on the audio thread.  If the background thread has flagged a device change, switches to the default device first.
		 **/
		virtual void										UndirtyState();

		/**
		 * Switches to the system's default device.  Called on the audio thread after the background thread flags a lost device or a change in the set of devices.
		 *	The existing device is reopened on the default device if possible (keeping the context, source, and buffers); otherwise audio is reinitialized.
		 * 
		 * \return Returns true if audio is playing on the default device.
		 **/
		bool												SwitchToDefaultDevice();

		/**
		 * Undirties the format.  Called only when the new format differs from the old.
		 * 
		 * \param _fFormat The new format to set.
		 **/
		virtual void										UndirtyFormat( const LSN_AUDIO_FORMAT &_fFormat );

		/**
		 * Unqueues a buffer by index.
		 * 
		 * \param _ui64Idx The buffer index to unqueue.  It is derived from the number of buffers queued and will almost always be larger than LSN_AUDIO_BUFFERS.
		 * \return Returns true if the unqueing succeeded.
		 **/
		virtual bool										UnqueueBuffer( uint64_t _ui64Idx ) {
			if LSN_UNLIKELY( !m_bReady ) { return false; }
			return m_oasSource.UnqueueBuffer( m_oabBuffers[_ui64Idx%LSN_AUDIO_BUFFERS].Id() );
		}

		/**
		 * Buffers and queues the given local data.
		 * 
		 * \param _ui64Idx The global number of queues that have been made, which can be used to derive a buffer index into which to queue the given data.
		 * \param _pvData The data to buffer and queue.
		 * \param _sSizeInBytes The size, in bytes, of the data to which _pvData points.
		 * \param _ui32Freq The frequency of the given data.
		 * \return Returns true if buffering and queuing succeed.
		 **/
		virtual bool										QueueBuffer( uint64_t _ui64Idx, const void * _pvData, size_t _sSizeInBytes, uint32_t _ui32Freq );

		/**
		 * Are the buffers playing?
		 *
		 * \return Returns true if the audio source is streaming through the queued buffers at the moment.
		 **/
		virtual bool										IsPlaying() const { return m_bReady && m_oasSource.GetState() == AL_PLAYING; }

		/**
		 * Begins playing the queued buffers.
		 * 
		 * \return Returns false if there is an error playing the buffers.
		 **/
		virtual bool										Play() { return m_bReady && m_oasSource.Play(); }

		/**
		 * Buffers samples from floating-point to the AL_FORMAT_MONO8 format.
		 * 
		 * \param _pfSamples The samples to buffer.
		 * \param _sTotal The number of samples to which _pfSamples points.
		 * \return Returns true if the buffer succeeded.
		 **/
		virtual bool										BufferMono8( const float * _pfSamples, size_t _sTotal );

		/**
		 * Buffers samples from floating-point to the AL_FORMAT_MONO16 format.
		 * 
		 * \param _pfSamples The samples to buffer.
		 * \param _sTotal The number of samples to which _pfSamples points.
		 * \return Returns true if the buffer succeeded.
		 **/
		virtual bool										BufferMono16( const float * _pfSamples, size_t _sTotal );

		/**
		 * Buffers samples from floating-point to the AL_FORMAT_MONO_FLOAT32 format.
		 * 
		 * \param _pfSamples The samples to buffer.
		 * \param _sTotal The number of samples to which _pfSamples points.
		 * \return Returns true if the buffer succeeded.
		 **/
		virtual bool										BufferMonoF32( const float * _pfSamples, size_t _sTotal );

		/**
		 * Gets the total number of buffers processed.
		 *
		 * \return Returns the total number of buffers processed.
		 **/
		virtual uint32_t									BuffersProcessed() const { return m_bReady ? m_oasSource.BuffersProcessed() : 0; }

		/**
		 * The main loop of the background device checking thread.
		 * Sleeps for 1000 milliseconds between checks. If the device is disconnected, or a device is connected or disconnected, or the default
		 *	device changes, it sets the m_bDeviceLost flag for the audio thread to handle safely (by switching to the default device).
		 */
		void												DeviceCheckLoop() {
			std::unique_lock<std::mutex> ulLock( m_mxDeviceCheckMutex );
			
			while ( m_bRunDeviceCheckThread ) {
				if ( m_cvDeviceCheckCv.wait_for( ulLock, std::chrono::milliseconds( 1000 ), [this]{ return !m_bRunDeviceCheckThread; } ) ) {
					break;
				}
				
				if ( !m_bDeviceLost ) {
					if ( m_oadDevice.Device() != nullptr && !COpenAl::CheckDeviceStatus( m_oadDevice.Device() ) ) {
						::printf( "Background Thread: Device lost. Flagging for reinitialization...\n" );
						
						m_bDeviceLost = true;
					}
					else {
						std::vector<std::string> vDevices;
						// We need a dummy device to enumerate the audio devices.
						COpenAlDevice oadDummy;
						if ( COpenAlDevice::GetAudioDevices( vDevices, oadDummy ) && vDevices != m_vKnownDevices ) {
							::printf( "Background Thread: Audio devices changed. Flagging for a switch to the default device...\n" );
							
							m_bDeviceLost = true;
						}
					}
				}
			}
		}

		/**
		 * Gets the OpenAL format enum given a general format descriptor.
		 * 
		 * \param _sfFormat The format descriptor.
		 * \return Returns the OpenAL enum that represents _fFormat.
		 **/
		static ALenum										FormatToEnum( const LSN_SAMPLE_FORMAT &_sfFormat );


	private :
		// == Types.
		typedef CAudioBase									Parent;
	};

}	// namespace lsn

#endif  // #ifdef LSN_OPENAL
