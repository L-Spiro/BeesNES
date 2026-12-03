#pragma once

#ifdef __APPLE__

#import <Cocoa/Cocoa.h>

#include "../Portable/LSNPortableInputLayouts.h"
#include "../Portable/LSNPortableInputModels.h"

#include <string>
#include <vector>

namespace lsn {

	namespace macui {

		/**
		 * Converts a UTF-8 string to an NSString.
		 *
		 * \param _sText The UTF-8 string.
		 * \return Returns the NSString (an empty string if the text is not valid UTF-8).
		 */
		inline NSString *										Ns( const std::string &_sText ) {
			NSString * psRet = [NSString stringWithUTF8String:_sText.c_str()];
			return psRet ? psRet : @"";
		}

		/**
		 * Converts a UTF-8 C string to an NSString.
		 *
		 * \param _pcText The UTF-8 string, or nullptr.
		 * \return Returns the NSString.
		 */
		inline NSString *											Ns( const char * _pcText ) {
			return Ns( std::string( _pcText ? _pcText : "" ) );
		}

		/**
		 * Converts an NSString to a UTF-8 string.
		 *
		 * \param _psText The NSString, or nil.
		 * \return Returns the UTF-8 string.
		 */
		inline std::string											Str( NSString * _psText ) {
			const char * pcText = _psText ? [_psText UTF8String] : nullptr;
			return pcText ? std::string( pcText ) : std::string();
		}

		/**
		 * Converts a layout rectangle to an NSRect.
		 *
		 * \param _rRect The layout rectangle.
		 * \return Returns the NSRect.
		 */
		inline NSRect												R( const lsn::LSN_UI_RECT &_rRect ) {
			return NSMakeRect( _rRect.iX, _rRect.iY, _rRect.iW, _rRect.iH );
		}

		/**
		 * Converts a layout rectangle to an NSRect, made taller (centered) to fit the native control.
		 *
		 * \param _rRect The layout rectangle.
		 * \param _iGrowH The number of points to add to the height.
		 * \return Returns the NSRect.
		 */
		inline NSRect												R( const lsn::LSN_UI_RECT &_rRect, int _iGrowH ) {
			return NSMakeRect( _rRect.iX, _rRect.iY - _iGrowH / 2, _rRect.iW, _rRect.iH + _iGrowH );
		}

		/**
		 * Adds a label to a view.
		 *
		 * \param _pvParent The view.
		 * \param _rRect The layout rectangle of the label.
		 * \param _sText The UTF-8 text.
		 * \return Returns the label.
		 */
		inline NSTextField *										Label( NSView * _pvParent, const lsn::LSN_UI_RECT &_rRect, const std::string &_sText ) {
			NSTextField * ptfRet = [NSTextField labelWithString:Ns( _sText )];
			ptfRet.frame = R( _rRect, 2 );
			ptfRet.lineBreakMode = NSLineBreakByTruncatingTail;
			[_pvParent addSubview:ptfRet];
			return ptfRet;
		}

		/**
		 * Adds a push button to a view.
		 *
		 * \param _pvParent The view.
		 * \param _rRect The layout rectangle of the button.
		 * \param _sText The UTF-8 title.
		 * \param _idTarget The target of the action.
		 * \param _sAction The action.
		 * \param _iTag The tag of the button.
		 * \return Returns the button.
		 */
		inline NSButton *											Button( NSView * _pvParent, const lsn::LSN_UI_RECT &_rRect, const std::string &_sText, id _idTarget, SEL _sAction, NSInteger _iTag ) {
			NSButton * pbRet = [NSButton buttonWithTitle:Ns( _sText ) target:_idTarget action:_sAction];
			pbRet.frame = R( _rRect, 6 );
			pbRet.tag = _iTag;
			pbRet.lineBreakMode = NSLineBreakByTruncatingTail;
			[_pvParent addSubview:pbRet];
			return pbRet;
		}

		/**
		 * Adds a check box to a view.
		 *
		 * \param _pvParent The view.
		 * \param _rRect The layout rectangle of the check box.
		 * \param _sText The UTF-8 title.
		 * \param _idTarget The target of the action.
		 * \param _sAction The action.
		 * \param _iTag The tag of the check box.
		 * \return Returns the check box.
		 */
		inline NSButton *											Check( NSView * _pvParent, const lsn::LSN_UI_RECT &_rRect, const std::string &_sText, id _idTarget, SEL _sAction, NSInteger _iTag ) {
			NSButton * pbRet = [NSButton checkboxWithTitle:Ns( _sText ) target:_idTarget action:_sAction];
			pbRet.frame = R( _rRect, 2 );
			pbRet.tag = _iTag;
			[_pvParent addSubview:pbRet];
			return pbRet;
		}

		/**
		 * Adds a radio button to a view.
		 *
		 * \param _pvParent The view.
		 * \param _rRect The layout rectangle of the radio button.
		 * \param _sText The UTF-8 title.
		 * \param _idTarget The target of the action.
		 * \param _sAction The action.
		 * \param _iTag The tag of the radio button.
		 * \return Returns the radio button.
		 */
		inline NSButton *											Radio( NSView * _pvParent, const lsn::LSN_UI_RECT &_rRect, const std::string &_sText, id _idTarget, SEL _sAction, NSInteger _iTag ) {
			NSButton * pbRet = [NSButton radioButtonWithTitle:Ns( _sText ) target:_idTarget action:_sAction];
			pbRet.frame = R( _rRect, 2 );
			pbRet.tag = _iTag;
			[_pvParent addSubview:pbRet];
			return pbRet;
		}

		/**
		 * Adds a pop-up button (combo box) to a view.
		 *
		 * \param _pvParent The view.
		 * \param _rRect The layout rectangle of the pop-up button.
		 * \param _idTarget The target of the action.
		 * \param _sAction The action.
		 * \param _iTag The tag of the pop-up button.
		 * \return Returns the pop-up button.
		 */
		inline NSPopUpButton *										Popup( NSView * _pvParent, const lsn::LSN_UI_RECT &_rRect, id _idTarget, SEL _sAction, NSInteger _iTag ) {
			NSPopUpButton * ppbRet = [[NSPopUpButton alloc] initWithFrame:R( _rRect, 4 ) pullsDown:NO];
			ppbRet.target = _idTarget;
			ppbRet.action = _sAction;
			ppbRet.tag = _iTag;
			[_pvParent addSubview:ppbRet];
			return ppbRet;
		}

		/**
		 * Adds an edit field to a view.
		 *
		 * \param _pvParent The view.
		 * \param _rRect The layout rectangle of the field.
		 * \param _idDelegate The delegate of the field.
		 * \param _iTag The tag of the field.
		 * \return Returns the field.
		 */
		inline NSTextField *										Edit( NSView * _pvParent, const lsn::LSN_UI_RECT &_rRect, id<NSTextFieldDelegate> _idDelegate, NSInteger _iTag ) {
			NSTextField * ptfRet = [NSTextField textFieldWithString:@""];
			ptfRet.frame = R( _rRect );
			ptfRet.tag = _iTag;
			ptfRet.delegate = _idDelegate;
			[_pvParent addSubview:ptfRet];
			return ptfRet;
		}

		/**
		 * Adds a titled group box to a view.
		 *
		 * \param _pvParent The view.
		 * \param _rRect The layout rectangle of the box.
		 * \param _sText The UTF-8 title.
		 * \return Returns the group box.
		 */
		inline NSBox *												Group( NSView * _pvParent, const lsn::LSN_UI_RECT &_rRect, const std::string &_sText ) {
			NSBox * pbRet = [[NSBox alloc] initWithFrame:R( _rRect )];
			pbRet.title = Ns( _sText );
			pbRet.titlePosition = NSAtTop;
			pbRet.boxType = NSBoxPrimary;
			[_pvParent addSubview:pbRet];
			return pbRet;
		}

		/**
		 * Sets the items of a pop-up button (only if they changed) and its selection.
		 *
		 * \param _ppbPopup The pop-up button.
		 * \param _vItems The UTF-8 items.
		 * \param _iSel The index of the item to select, or -1 to keep the selection.
		 */
		inline void												SetItems( NSPopUpButton * _ppbPopup, const std::vector<std::string> &_vItems, int _iSel ) {
			NSArray<NSString *> * paOld = _ppbPopup.itemTitles;
			bool bSame = paOld.count == _vItems.size();
			for ( size_t I = 0; bSame && I < _vItems.size(); ++I ) {
				bSame = [paOld[I] isEqualToString:Ns( _vItems[I] )];
			}
			if ( !bSame ) {
				[_ppbPopup removeAllItems];
				for ( const auto & sThis : _vItems ) {
					[_ppbPopup.menu addItemWithTitle:Ns( sThis ) action:nil keyEquivalent:@""];
				}
			}
			if ( _iSel >= 0 && _iSel < NSInteger( _vItems.size() ) && _ppbPopup.indexOfSelectedItem != _iSel ) { [_ppbPopup selectItemAtIndex:_iSel]; }
		}

		/**
		 * Gets the texts of choices.
		 *
		 * \param _vChoices The choices.
		 * \return Returns the UTF-8 texts.
		 */
		inline std::vector<std::string>							Texts( const std::vector<lsn::LSN_UI_CHOICE> &_vChoices ) {
			std::vector<std::string> vRet;
			for ( const auto & cThis : _vChoices ) { vRet.push_back( cThis.sText ); }
			return vRet;
		}

		/**
		 * Sets the text of a control if it changed.
		 *
		 * \param _pcControl The control.
		 * \param _sText The UTF-8 text.
		 */
		inline void												SetText( NSControl * _pcControl, const std::string &_sText ) {
			NSString * psText = Ns( _sText );
			if ( ![_pcControl.stringValue isEqualToString:psText] ) { _pcControl.stringValue = psText; }
		}

		/**
		 * Sets the title of a button if it changed.
		 *
		 * \param _pbButton The button.
		 * \param _sText The UTF-8 title.
		 */
		inline void												SetTitle( NSButton * _pbButton, const std::string &_sText ) {
			NSString * psText = Ns( _sText );
			if ( ![_pbButton.title isEqualToString:psText] ) { _pbButton.title = psText; }
		}

		/**
		 * Adds a tab view whose content area is a given size.
		 *
		 * \param _pvParent The view.
		 * \param _pOrigin The position of the tab view.
		 * \param _vPages The views of the pages.
		 * \param _vLabels The UTF-8 labels of the pages.
		 * \param _iW The width of the content area.
		 * \param _iH The height of the content area.
		 * \return Returns the tab view.
		 */
		inline NSTabView *											Tabs( NSView * _pvParent, NSPoint _pOrigin, const std::vector<NSView *> &_vPages, const std::vector<std::string> &_vLabels, int _iW, int _iH ) {
			NSTabView * ptvRet = [[NSTabView alloc] initWithFrame:NSMakeRect( _pOrigin.x, _pOrigin.y, 2000, 2000 )];
			ptvRet.allowsTruncatedLabels = YES;
			for ( size_t I = 0; I < _vPages.size(); ++I ) {
				NSTabViewItem * ptviItem = [[NSTabViewItem alloc] initWithIdentifier:@( I )];
				ptviItem.label = Ns( _vLabels[I] );
				ptviItem.view = _vPages[I];
				[ptvRet addTabViewItem:ptviItem];
			}
			const NSRect rContent = ptvRet.contentRect;
			const CGFloat fExtraW = 2000.0 - rContent.size.width;
			const CGFloat fExtraH = 2000.0 - rContent.size.height;
			[ptvRet setFrameSize:NSMakeSize( _iW + fExtraW, _iH + fExtraH )];
			[_pvParent addSubview:ptvRet];
			return ptvRet;
		}

		/**
		 * Creates a dialog window (not released when closed), centered on the screen.
		 *
		 * \param _sTitle The UTF-8 title.
		 * \param _sSize The size of the content area.
		 * \param _pvContent The content view.
		 * \param _bResizable If true, the window can be resized.
		 * \return Returns the window.
		 */
		inline NSWindow *											MakeWindow( const std::string &_sTitle, NSSize _sSize, NSView * _pvContent, bool _bResizable = false ) {
			NSWindowStyleMask wsmStyle = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable;
			if ( _bResizable ) { wsmStyle |= NSWindowStyleMaskResizable; }
			NSWindow * pwRet = [[NSWindow alloc] initWithContentRect:NSMakeRect( 0, 0, _sSize.width, _sSize.height )
				styleMask:wsmStyle backing:NSBackingStoreBuffered defer:NO];
			pwRet.title = Ns( _sTitle );
			pwRet.releasedWhenClosed = NO;
			pwRet.contentView = _pvContent;
			[pwRet center];
			return pwRet;
		}

	}

}

#endif
