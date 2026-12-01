#pragma once

#ifdef __APPLE__

#import <Cocoa/Cocoa.h>

#include "../Portable/LSNPortableInputLayouts.h"
#include "../Portable/LSNPortableInputModels.h"

#include <string>
#include <vector>

namespace lsn {

	namespace macui {

		inline NSString *										Ns( const std::string &_sText ) {
			NSString * psRet = [NSString stringWithUTF8String:_sText.c_str()];
			return psRet ? psRet : @"";
		}

		inline NSString *											Ns( const char * _pcText ) {
			return Ns( std::string( _pcText ? _pcText : "" ) );
		}

		inline std::string											Str( NSString * _psText ) {
			const char * pcText = _psText ? [_psText UTF8String] : nullptr;
			return pcText ? std::string( pcText ) : std::string();
		}

		inline NSRect												R( const lsn::LSN_UI_RECT &_rRect ) {
			return NSMakeRect( _rRect.iX, _rRect.iY, _rRect.iW, _rRect.iH );
		}

		inline NSRect												R( const lsn::LSN_UI_RECT &_rRect, int _iGrowH ) {
			return NSMakeRect( _rRect.iX, _rRect.iY - _iGrowH / 2, _rRect.iW, _rRect.iH + _iGrowH );
		}

		inline NSTextField *										Label( NSView * _pvParent, const lsn::LSN_UI_RECT &_rRect, const std::string &_sText ) {
			NSTextField * ptfRet = [NSTextField labelWithString:Ns( _sText )];
			ptfRet.frame = R( _rRect, 2 );
			ptfRet.lineBreakMode = NSLineBreakByTruncatingTail;
			[_pvParent addSubview:ptfRet];
			return ptfRet;
		}

		inline NSButton *											Button( NSView * _pvParent, const lsn::LSN_UI_RECT &_rRect, const std::string &_sText, id _idTarget, SEL _sAction, NSInteger _iTag ) {
			NSButton * pbRet = [NSButton buttonWithTitle:Ns( _sText ) target:_idTarget action:_sAction];
			pbRet.frame = R( _rRect, 6 );
			pbRet.tag = _iTag;
			pbRet.lineBreakMode = NSLineBreakByTruncatingTail;
			[_pvParent addSubview:pbRet];
			return pbRet;
		}

		inline NSButton *											Check( NSView * _pvParent, const lsn::LSN_UI_RECT &_rRect, const std::string &_sText, id _idTarget, SEL _sAction, NSInteger _iTag ) {
			NSButton * pbRet = [NSButton checkboxWithTitle:Ns( _sText ) target:_idTarget action:_sAction];
			pbRet.frame = R( _rRect, 2 );
			pbRet.tag = _iTag;
			[_pvParent addSubview:pbRet];
			return pbRet;
		}

		inline NSButton *											Radio( NSView * _pvParent, const lsn::LSN_UI_RECT &_rRect, const std::string &_sText, id _idTarget, SEL _sAction, NSInteger _iTag ) {
			NSButton * pbRet = [NSButton radioButtonWithTitle:Ns( _sText ) target:_idTarget action:_sAction];
			pbRet.frame = R( _rRect, 2 );
			pbRet.tag = _iTag;
			[_pvParent addSubview:pbRet];
			return pbRet;
		}

		inline NSPopUpButton *										Popup( NSView * _pvParent, const lsn::LSN_UI_RECT &_rRect, id _idTarget, SEL _sAction, NSInteger _iTag ) {
			NSPopUpButton * ppbRet = [[NSPopUpButton alloc] initWithFrame:R( _rRect, 4 ) pullsDown:NO];
			ppbRet.target = _idTarget;
			ppbRet.action = _sAction;
			ppbRet.tag = _iTag;
			[_pvParent addSubview:ppbRet];
			return ppbRet;
		}

		inline NSTextField *										Edit( NSView * _pvParent, const lsn::LSN_UI_RECT &_rRect, id<NSTextFieldDelegate> _idDelegate, NSInteger _iTag ) {
			NSTextField * ptfRet = [NSTextField textFieldWithString:@""];
			ptfRet.frame = R( _rRect );
			ptfRet.tag = _iTag;
			ptfRet.delegate = _idDelegate;
			[_pvParent addSubview:ptfRet];
			return ptfRet;
		}

		inline NSBox *												Group( NSView * _pvParent, const lsn::LSN_UI_RECT &_rRect, const std::string &_sText ) {
			NSBox * pbRet = [[NSBox alloc] initWithFrame:R( _rRect )];
			pbRet.title = Ns( _sText );
			pbRet.titlePosition = NSAtTop;
			pbRet.boxType = NSBoxPrimary;
			[_pvParent addSubview:pbRet];
			return pbRet;
		}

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

		inline std::vector<std::string>							Texts( const std::vector<lsn::LSN_UI_CHOICE> &_vChoices ) {
			std::vector<std::string> vRet;
			for ( const auto & cThis : _vChoices ) { vRet.push_back( cThis.sText ); }
			return vRet;
		}

		inline void												SetText( NSControl * _pcControl, const std::string &_sText ) {
			NSString * psText = Ns( _sText );
			if ( ![_pcControl.stringValue isEqualToString:psText] ) { _pcControl.stringValue = psText; }
		}

		inline void												SetTitle( NSButton * _pbButton, const std::string &_sText ) {
			NSString * psText = Ns( _sText );
			if ( ![_pbButton.title isEqualToString:psText] ) { _pbButton.title = psText; }
		}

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

		inline NSWindow *											MakeWindow( const std::string &_sTitle, NSSize _sSize, NSView * _pvContent ) {
			NSWindow * pwRet = [[NSWindow alloc] initWithContentRect:NSMakeRect( 0, 0, _sSize.width, _sSize.height )
				styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable) backing:NSBackingStoreBuffered defer:NO];
			pwRet.title = Ns( _sTitle );
			pwRet.releasedWhenClosed = NO;
			pwRet.contentView = _pvContent;
			[pwRet center];
			return pwRet;
		}

	}

}

#endif
