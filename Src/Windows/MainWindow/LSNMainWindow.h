#ifdef LSN_USE_WINDOWS

/**
 * Copyright L. Spiro 2022
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The main window of the emulator.
 */

#pragma once

#include "../../BeesNES/LSNBeesNes.h"
#include "../../Display/LSNDisplayHost.h"
#include "../../Input/LSNDirectInput8Controller.h"
#include "../../Input/LSNInputPoller.h"
#include "../../Options/LSNWindowOptions.h"

#ifdef LSN_DX9
#include "../../GPU/DirectX9/LSNDirectX9.h"
#include "../../GPU/DirectX9/LSNDirectX9Device.h"
#include "../../GPU/DirectX9/LSNDirectX9NesPresenter.h"
#endif	// #ifdef LSN_DX9

#include <CriticalSection/LSWCriticalSection.h>
#include <ImageList/LSWImageList.h>
#include <Images/LSWBitmap.h>
#include <MainWindow/LSWMainWindow.h>
#include <thread>

using namespace lsw;

namespace lsw {
	class CStatusBar;
}

namespace lsn {
	
	/**
	 * Class CMainWindow
	 * \brief The main window of the emulator.
	 *
	 * Description: The main window of the emulator.
	 */
	class CMainWindow : public lsw::CMainWindow, public lsn::CDisplayHost, public lsn::CInputPoller {
		
	public :
		CMainWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );
		~CMainWindow();


		// == Enumerations.
		// Images.
		enum LSN_IMAGES {
			LSN_I_OPENROM,
			LSN_I_OPTIONS,

			LSN_I_TOTAL,
		};


		// == Functions.
		/**
		 * The WM_INITDIALOG handler.
		 *
		 * \return Returns an LSW_HANDLED code.
		 */
		virtual LSW_HANDLED						InitDialog();

		/**
		 * Handles the WM_COMMAND message.
		 *
		 * \param _wCtrlCode 0 = from menu, 1 = from accelerator, otherwise it is a Control-defined notification code.
		 * \param _wId The ID of the control if _wCtrlCode is not 0 or 1.
		 * \param _pwSrc The source control if _wCtrlCode is not 0 or 1.
		 * \return Returns an LSW_HANDLED code.
		 */
		virtual LSW_HANDLED						Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc );

		/**
		 * Handles WM_COMMAND from a menu.
		 * \brief Invoked for menu command selections.
		 *
		 * \param _Id The menu command identifier.
		 * \return Returns a LSW_HANDLED code.
		 */
		virtual LSW_HANDLED						MenuCommand( WORD _wId ) { return Command( 0, _wId, nullptr ); }

		/**
		 * Handles WM_USER/custom messages.
		 * 
		 * \param _uMsg The message to handle.
		 * \param _wParam Additional message-specific information.
		 * \param _lParam Additional message-specific information.
		 * \return Returns an LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED						CustomPrivateMsg( UINT _uMsg, WPARAM /*_wParam*/, LPARAM /*_lParam*/ );

		/**
		 * Handles WM_NCDESTROY.
		 * \brief Final cleanup after the non-client area is destroyed.
		 *
		 * This is the last message a window receives. Use to clear pointers stored in GWLP_USERDATA
		 * and to finalize per-window allocations.
		 *
		 * \return Returns LSW_H_CONTINUE to allow default processing; return LSW_H_HANDLED to stop it.
		 */
		virtual LSW_HANDLED						NcDestroy();

		/**
		 * Handles WM_GETMINMAXINFO.
		 * \brief Provides minimum/maximum tracking sizes.
		 *
		 * Override to fill *(_pmmiInfo) with size constraints.
		 *
		 * \param _pmmiInfo Pointer to a MINMAXINFO structure to populate.
		 * \return Returns a LSW_HANDLED code.
		 */
		virtual LSW_HANDLED						GetMinMaxInfo( MINMAXINFO * _pmmiInfo );

		/**
		 * Handles WM_PAINT.
		 * \brief Performs painting for the client area.
		 *
		 * \return Returns a LSW_HANDLED code.
		 */
		virtual LSW_HANDLED						Paint();

		/**
		 * Handles WM_ERASEBKGND.
		 * \brief Allows custom background erasing.
		 *
		 * \param _hDc Device context provided for erasing.
		 * \return Returns a LSW_HANDLED code.
		 */
		virtual LSW_HANDLED						EraseBkgnd( HDC /*_hDc*/ );

		/**
		 * Handles WM_MOVE.
		 * \brief Notified when the window is moved.
		 *
		 * \param _lX New x-position of the window (screen coordinates).
		 * \param _lY New y-position of the window (screen coordinates).
		 * \return Returns a LSW_HANDLED code.
		 */
		virtual LSW_HANDLED						Move( LONG _lX, LONG _lY );

		/**
		 * Handles WM_ACTIVATE.
		 * \brief Notified when the window is activated or deactivated.  Tells the APU when BeesNES goes to or comes from the background.
		 *
		 * \param _bMinimized Specifies the minimized state of the window being activated or deactivated.
		 * \param _wActivationMode Specifies whether the window is being activated or deactivated.
		 * \param _pwWidget The window being activated or deactivated (the other one), if it is one of ours.
		 * \return Returns a LSW_HANDLED code.
		 */
		virtual LSW_HANDLED						Activate( BOOL _bMinimized, WORD _wActivationMode, CWidget * _pwWidget );

		/**
		 * The WM_KEYDOWN handler.
		 *
		 * \param _uiKeyCode The virtual-key code of the nonsystem key.
		 * \param _uiFlags The repeat count, scan code, extended-key flag, context code, previous key-state flag, and transition-state flag.
		 * \return Returns an LSW_HANDLED code.
		 */
		virtual LSW_HANDLED						KeyDown( UINT _uiKeyCode, UINT _uiFlags );

		/**
		 * The WM_INPUT handler.
		 *
		 * \param _iCode The input code. Use GET_RAWINPUT_CODE_WPARAM macro to get the value. Can be one of the following values: RIM_INPUT, RIM_INPUTSINK.
		 * \param _hRawInput A HRAWINPUT handle to the RAWINPUT structure that contains the raw input from the device. To get the raw data, use this handle in the call to GetRawInputData.
		 * \return Returns an LSW_HANDLED code.
		 */
		virtual LSW_HANDLED						Input( INT _iCode, HRAWINPUT _hRawInput );

		/**
		 * The WM_INPUT_DEVICE_CHANGE handler.
		 *
		 * \param _iNotifCode This parameter can be one of the following values: GIDC_ARRIVAL, GIDC_REMOVAL.
		 * \param _hDevice The HANDLE to the raw input device.
		 * \return Returns an LSW_HANDLED code.
		 */
		virtual LSW_HANDLED						InputDeviceChanged( INT _iNotifCode, HANDLE _hDevice );

		/**
		 * The WM_SIZE handler.
		 *
		 * \param _wParam The type of resizing requested.
		 * \param _lWidth The new width of the client area.
		 * \param _lHeight The new height of the client area.
		 * \return Returns a LSW_HANDLED enumeration.
		 */
		virtual LSW_HANDLED						Size( WPARAM _wParam, LONG _lWidth, LONG _lHeight );

		/**
		 * The WM_EXITSIZEMOVE handler.
		 * 
		 * \return Returns a LSW_HANDLED enumeration.
		 **/
		virtual LSW_HANDLED						ExitSizeMove();

		/**
		 * The WM_SIZING handler.
		 *
		 * \param _iEdge The edge of the window that is being sized.
		 * \param _prRect A pointer to a RECT structure with the screen coordinates of the drag rectangle. To change the size or position of the drag rectangle, an application must change the members of this structure.
		 * \return Returns a LSW_HANDLED enumeration.
		 */
		virtual LSW_HANDLED						Sizing( INT _iEdge, LSW_RECT * _prRect );

		/**
		 * The WM_INITMENUPOPUP handler.
		 *
		 * \param _hMenu A handle to the drop-down menu or submenu.
		 * \param _wPos The zero-based relative position of the menu item that opens the drop-down menu or submenu.
		 * \param _bIsWindowMenu Indicates whether the drop-down menu is the window menu. If the menu is the window menu, this parameter is TRUE; otherwise, it is FALSE.
		 * \return Returns an LSW_HANDLED code.
		 */
		virtual LSW_HANDLED						InitMenuPopup( HMENU /*_hMenu*/, WORD /*_wPos*/, BOOL /*_bIsWindowMenu*/ );

		/**
		 * The WM_SYSCOMMAND handler.
		 * 
		 * \param _wCommand The type of system command requested.  One of the SC_* values.
		 * \param _iMouseX Specifies the horizontal position of the cursor, in screen coordinates, if a window menu command is chosen with the mouse. Otherwise, this parameter is not used.
		 * \param _iMouseY Specifies the vertical position of the cursor, in screen coordinates, if a window menu command is chosen with the mouse. This parameter is 1 if the command is chosen using a system accelerator, or zero if using a mnemonic.
		 * \return Returns an LSW_HANDLED code.  Return LSW_H_HANDLED to prevent the command from being sent to the default procedure.
		 **/
		virtual LSW_HANDLED						SysCommand( WORD _wCommand, int /*_iMouseX*/, int /*_iMouseY*/ );

		/**
		 * Handles WM_HOTKEY.  Hotkeys registered through the hotkey manager (such as cheat hotkeys) are dispatched to it.
		 * 
		 * \param _iIdentifier The identifier of the hotkey that generated the message.
		 * \param _iVirtualKey The virtual-key code of the hotkey.
		 * \param _iMod The modifier keys.
		 * \return Returns an LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED						Hotkey( INT _iIdentifier, INT _iVirtualKey, INT _iMod );

		/**
		 * Advances the emulation state by the amount of time that has passed since the last advancement.
		 */
		void									Tick();

		/**
		 * Informs the host that a frame has been rendered.  This typically causes a display update and a framebuffer swap.
		 */
		virtual void							Swap();

		/**
		 * Informs the host that a frame has been rendered.  This typically causes a display update and a framebuffer swap.
		 *
		 * \param _bActuallySwap If true, the source buffer is swapped.  Set to false to re-render the previous source buffer. 
		 */
		void									SwapInternal( bool _bActuallySwap = true );

		/**
		 * Starts running the rom on a thread.  Tick() no longer becomes useful while the emulator is running in its own thread.
		 */
		virtual void							StartThread();

		/**
		 * Stops the game thread and waits for it to join before returning.
		 */
		virtual void							StopThread();

		/**
		 * Polls the given port and returns a byte containing the result of polling by combining the LSN_INPUT_BITS values.
		 *
		 * \param _ui8Value The value being written to $4016.
		 * \return Returns the result of polling the given port.
		 */
		virtual void							PollPort( uint8_t _ui8Value );

		/**
		 * Handles a read of $4016/$4017.
		 * 
		 * \param _ui16Address The address being read.
		 * \return Returns the desired read value.
		 **/
		virtual uint8_t							Read( uint16_t _ui16Address );

		/**
		 * Gets the turbo-pattern presets.
		 * 
		 * \return Returns a reference to the turbo-pattern presets.
		 **/
		inline CTurboPatterns &					TurboPatterns() { return m_bnEmulator.TurboPatterns(); }

		/**
		 * Locks the controller array for external access.  Always pair with a call to UnlockControllers().
		 **/
		inline void								LockControllers() const {
			m_csControllerCrit.EnterCriticalSection();
		}

		/**
		 * Unlocks the controller array after external access is concluded.  Always pair with a call to LockControllers().
		 **/
		inline void								UnlockControllers() const {
			m_csControllerCrit.LeaveCriticalSection();
		}

		/**
		 * Gets the current controller array.  Must have previously called LockControllers().  Call LockControllers() when done with the controller array.
		 * 
		 * \return Returns a constant reference to the controller array.
		 **/
		inline const std::vector<CUsbControllerBase *> &
												Controllers() const {
			return m_pdi8cControllers;
		}

		/**
		 * Virtual client rectangle.  Can be used for things that need to be adjusted based on whether or not status bars, toolbars, etc. are present.
		 *
		 * \param _pwChild Optional child control.
		 * \return Returns the virtual client rectangle of this object or of the optional child object.
		 */
		virtual const LSW_RECT					VirtualClientRect( const CWidget * _pwChild ) const;

		/**
		 * Gets the render target width, accounting for any extra debug information to be displayed on the side.
		 *
		 * \return Returns the width of the console screen plsu any side debug information.
		 */
		LONG									RenderTargetWidth() const {
			return m_bnEmulator.RenderTargetWidth();
		}

		/**
		 * Gets the final display width.
		 *
		 * \param _dScale A scale override or -1.0 to use m_dScale.
		 * \return Returns the final display width (native width * scale * ratio).
		 */
		LONG									FinalWidth( double _dScale = -1.0 ) const {
			if ( _dScale == -1.0 ) { _dScale = m_bnEmulator.GetScale(); }
			return LONG( std::round( RenderTargetWidth() * _dScale * m_bnEmulator.GetRatio() ) );
		}

		/**
		 * Gets the final display height.
		 *
		 * \param _dScale A scale override or -1.0 to use m_dScale.
		 * \return Returns the final display height (native height * scale).
		 */
		LONG									FinalHeight( double _dScale = -1.0 ) const {
			if ( _dScale == -1.0 ) { _dScale = m_bnEmulator.GetScale(); }
			return m_pdcClient ? LONG( std::round( m_pdcClient->DisplayHeight() * _dScale ) ) : 0;
		}

		/**
		 * Gets the status bar.
		 *
		 * \return the status bar.
		 */
		lsw::CStatusBar *						StatusBar();

		/**
		 * Gets the status bar.
		 *
		 * \return the status bar.
		 */
		const lsw::CStatusBar *					StatusBar() const;

		/**
		 * Updates the GPU palette for GPU-enabled palette rendering.
		 **/
		void									UpdateGpuPalette();

		/**
		 * Shows the iPatch window.
		 **/
		void									ShowPatchWindow();

		/**
		 * Shows the Wave Editor.
		 **/
		void									ShowWavEditor();

		/**
		 * Shows the Cheats dialog.
		 **/
		void									ShowCheats();

		/**
		 * Shows the About dialog.
		 **/
		void									ShowAbout();

		/**
		 * Starts recording a video if not recording, otherwise stops recording (or cancels a recording that is waiting for its start
		 *	condition).  Used by both the Record menu item and its hotkey.  Any error is shown in a message box.
		 **/
		void									ToggleVideoRecording();

		/**
		 * Takes a screenshot of the next frame that is drawn (the current frame is drawn again if no new frame is coming).  Used by both the
		 *	Take Screenshot menu item and its hotkey.  Does nothing if no ROM is loaded.
		 **/
		void									TakeScreenshot();

		/**
		 * Exports the composite signal of the last complete frame (every PPU dot, including sync, blanking, color burst, and borders) to
		 *	the Signals folder.  Used by both the Export PPU Signal menu item and its hotkey.  Does nothing if no ROM is loaded.
		 **/
		void									ExportPpuSignal();

		/**
		 * Opens one of the folders into which the emulator saves files in Explorer, creating it first if nothing has been saved into it yet.
		 * 
		 * \param _ofFolder The folder to open.
		 **/
		void									OpenOutputFolder( CBeesNes::LSN_OUTPUT_FOLDER _ofFolder );

		/**
		 * Shows the Video Recording Settings dialog.  Changes apply to the next recording.
		 **/
		void									ShowVideoRecordingSettings();

		/**
		 * Shows the Play Input Movie dialog and starts playing the chosen movie (and recording a video of it if asked).  Any error is shown
		 *	in a message box.
		 **/
		void									ShowPlayInputMovie();

		/**
		 * Stops playing the input movie, and stops the video recording that was started with it.
		 **/
		void									StopInputMovie();

		/**
		 * Applies the video options (filters, palettes, and host display) to the emulator.  Used by the Video Options dialog for live previews.
		 **/
		void									ApplyVideoOptions();

		/**
		 * Draws the frame on screen again after the window changed size, entered or left full screen, or changed scale:  black if no ROM has
		 *	made a frame yet, otherwise the last PPU output through the current filter (see CBeesNes::RefreshFrame()).  GPU filters also
		 *	resize their swap chains first.  Does nothing while a ROM is running (its next frame is drawn soon enough).
		 **/
		void									RefreshView();

		/**
		 * Determines whether a ROM is loaded and running (not paused), in which case new frames are drawn as they are made.
		 *
		 * \return Returns true if a ROM is loaded and not paused.
		 **/
		bool									RomIsRunning();


	protected :
		// == Enumerations.
		/** Thread state. */
		enum LSN_THREAD_STATE : int32_t {
			LSN_TS_INACTIVE						= 0,
			LSN_TS_ACTIVE						= 1,
			LSN_TS_STOP							= -1,
		};


		// == Types.
		typedef lsw::CMainWindow				Parent;


		// == Members.
		/** The critical section for synchronizing Swap() and Paint(). */
		lsw::CCriticalSection					m_csRenderCrit;
		/** The critical section for reading controllers. */
		lsw::CCriticalSection					m_csControllerCrit;
		/** The emulator object. */
		CBeesNes								m_bnEmulator;
		/** DirectInput 8 controller inputs. */
		std::vector<CUsbControllerBase *>		m_pdi8cControllers;

		/** The last ROM file loaded. */
		std::u16string							m_u16sLastRom;
		/** The last ZIP file loaded. */
		std::u16string							m_u16sLastZip;
		/** The last input movie played. */
		std::wstring							m_wsInputMoviePath;
		/** How the last input movie was played. */
		LSN_INPUT_MOVIE_OPTIONS					m_imoInputMovie;

		/** Outside "is alive" atomic. */
		std::atomic_bool *						m_pabIsAlive;
		/** A clock. */
		lsn::CClock								m_cClock;
		/** Maximized resolution. */
		LSW_RECT								m_rMaxRect;
		/** Image list. */
		lsw::CImageList							m_iImages;
		/** Images. */
		lsw::CBitmap							m_bBitmaps[LSN_I_TOTAL];
		/** Image mapping. */
		INT										m_iImageMap[LSN_I_TOTAL];
		/** The BITMAPINFO header for blitting to the screen in software mode. */
		BITMAPINFO								m_biBlitInfo;
		/** The BITMAPINFO header for blitting the black bars around the screen when maximized. */
		BITMAPINFO								m_biBarInfo;
		/** Full-screen information. */
		LSW_WINDOW_PLACEMENT					m_wpPlacement;
		/** The bar pixels. */
		std::vector<uint8_t>					m_vBars;
		
		/** The emulator thread. */
		std::unique_ptr<std::thread>			m_ptThread;
		/** 0 = Thread Inactive. 1 = Thread Running. -1 = Thread Requested to Stop. */
		volatile std::atomic_int				m_aiThreadState;
		/** True while an LSN_GPU_DRAW is waiting in the message queue.  Posted messages outrank input and WM_PAINT, so only one is ever queued. */
		std::atomic_bool						m_abGpuDrawQueued = false;
		/** True while Paint() is called by this window (a draw request or a video-export frame) rather than by Windows (WM_PAINT). */
		bool									m_bInternalPaint = false;
		/** Set when a video-export error has been posted to the window and not yet handled. */
		std::atomic_bool						m_abVideoExportErrorPosted = false;
		/** If true, StopThread() renders any frame the emulation thread is waiting on while exporting a movie (false while the window is being destroyed). */
		bool									m_bExportRenderOnStop = true;
		/** The Patch window. */
		lsw::CWidget *							m_pwPatchWindow = nullptr;
		/** The WAV Editor window. */
		lsw::CWidget *							m_pwWavEditorWindow = nullptr;
		/** The Cheats window. */
		lsw::CWidget *							m_pwCheatshWindow = nullptr;
		/** The window/UI settings/options. */
		LSN_WINDOW_OPTIONS						m_woWindowOptions;

		/** Cached pointer to the status bar along the bottom. */
		lsw::CStatusBar *						m_psbCachedBar = nullptr;
		/** Cached statuc-bar rectangle. */
		LSW_RECT								m_rStatusBarRect;
		/** Palettes. */
		LSN_PALETTE_OPTIONS						m_poPalettes[LSN_PM_CONSOLE_TOTAL];
		
		/** Is the window maximized? */
		bool									m_bMaximized = false;
		


		// == Functions.
		/**
		 * Gets the window rectangle for correct output at a given scale and ratio.
		 *
		 * \param _dScale A scale override or -1.0 to use m_dScale.
		 * \return Returns the window rectangle for a given client area, derived from the desired output scale and ratio.
		 */
		LSW_RECT								FinalWindowRect( double _dScale = -1.0 ) const;

		/**
		 * Updates m_dRatio after a change to m_dRatioActual.
		 */
		void									UpdateRatio();

		/**
		 * Loads a ROM given its in-memory image and its file name.
		 *
		 * \param _vRom The in-memory ROM file.
		 * \param _s16Path The full path to the ROM.
		 * \return Returns true if loading of the ROM succeeded.
		 */
		bool									LoadRom( const std::vector<uint8_t> &_vRom, const std::u16string &_s16Path );

		/**
		 * After a ROM is loaded (with the emulation thread stopped), asks whether the cheats that are still enabled for a different ROM should
		 *	be kept (moved to the new ROM) or disabled, so that switching ROMs never silently applies or later re-applies cheats meant for
		 *	another game.
		 **/
		void									ResolveCheatsFromOtherRom();

		/**
		 * Loads a ROM file given a path to a ZIP and a file name inside the ZIP.
		 * 
		 * \param _s16ZipPath The path to the ZIP file.
		 * \param _s16File The file name inside the ZIP path to load.
		 * \return Returns true if the file was loaded.
		 **/
		bool									LoadZipRom( const std::u16string &_s16ZipPath, const std::u16string &_s16File );

		/**
		 * Call when changing the m_psbSystem pointer to hook everything (display client, input polling, etc.) back up to the new system.
		 * 
		 * \param _bMoveWindow If true, te window is resized.
		 */
		void									UpdatedConsolePointer( bool _bMoveWindow = true );

		/**
		 * Updates the "Open Recent" menu.
		 **/
		void									UpdateOpenRecent();

		/**
		 * Registers for raw input.
		 * 
		 * \return Returns true if registration for raw input succeeded.
		 */
		bool									RegisterRawInput();

		/**
		 * Scans for USB controllers.
		 */
		void									ScanInputDevices();

		/**
		 * Destroys all controller inputs.
		 **/
		void									DestroyControllers();

		/**
		 * Informs that a child was removed from a child control (IE this control's child had a child control removed from it).
		 *	Is also called on the control from which a child was removed for convenience.
		 * 
		 * \param _pwChild The child being removed.
		 **/
		virtual void							ChildWasRemoved( const CWidget * _pwChild );

		/**
		 * The WM_DEVICECHANGE handler.
		 * 
		 * \param _wDbtEvent The event that has occurred.  One of the DBT_* values from the Dbt.h header file.
		 * \param _lParam A pointer to a structure that contains event-specific data. Its format depends on the value of the wParam parameter. For more information, refer to the documentation for each event.
		 * \return Returns an LSW_HANDLED code.
		 **/
		virtual LSW_HANDLED						DeviceChange( WORD _wDbtEvent, LPARAM _lParam );

		/**
		 * Enter borderless mode.
		 **/
		void									EnterBorderless();

		/**
		 * Leave borderless mode.
		 **/
		void									LeaveBorderless();

		/**
		 * Toggles borderless (full-screen) mode.  Used by both the borderless-exit key and the Full Screen menu item.
		 **/
		void									ToggleBorderless();

		/**
		 * Dispatches the WM_PAINT messages pending for this thread's windows.  Windows generates WM_PAINT only once no posted or input
		 *	messages are waiting, so a steady stream of LSN_GPU_DRAW posts would otherwise defer the repaints of every window on this
		 *	thread (dialogs included) for as long as the stream lasts.
		 **/
		void									FlushPendingPaints();

		/**
		 * Asks for the current frame to be drawn:  posts a draw request for GPU filters or invalidates the window for software filters.
		 *	Can be called from any thread.
		 **/
		void									RequestDraw();

		/**
		 * Called by the emulator (on the emulation thread) while it waits for a frame to be rendered for a recording.
		 *
		 * \param _pvParm A pointer to this object.
		 **/
		static void								ExportRedraw( void * _pvParm );

		/**
		 * Opens an HID device by its ID string.
		 *
		 * \param PARM The ID string of the device to open.
		 * \return Returns if the device was opened.  It handle will be stored in YYY.
		 */
		//bool									OpenHidDevice();

		/**
		 * The emulator thread.
		 *
		 * \param _pmwWindow Pointer to this object.
		 */
		static void								EmuThread( lsn::CMainWindow * _pmwWindow );
		
	};

}

#endif	// #ifdef LSN_USE_WINDOWS
