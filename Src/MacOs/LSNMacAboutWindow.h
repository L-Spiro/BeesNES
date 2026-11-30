/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The About dialog (the Windows CAboutWindow, in Cocoa):  the creator, the copyright, the link to the GitHub repository,
 *	and the credits and licenses of the third-party code, data, and icons.
 */


#pragma once

#ifdef __APPLE__

#import <Cocoa/Cocoa.h>

/**
 * Class LSNMacAboutWindow
 * \brief The About dialog.
 *
 * Description: The About dialog (the Windows CAboutWindow, in Cocoa):  the creator, the copyright, the link to the GitHub repository,
 *	and the credits and licenses of the third-party code, data, and icons.
 */
@interface LSNMacAboutWindow : NSObject <NSWindowDelegate>
/**
 * Shows the dialog and waits until it closes.
 *
 * \param _pwParent The window over which to center the dialog, or nil.
 */
+ ( void )												runModalForParent:( NSWindow * )_pwParent;
@end

#endif	// #ifdef __APPLE__
