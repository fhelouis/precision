// FCP PRECISION - finestra dell'Audio Unit: l'host chiede la vista a questa classe (kAudioUnitProperty_CocoaUI).
#import <AudioToolbox/AudioToolbox.h>
#import <AudioUnit/AUCocoaUIView.h>
#import <Cocoa/Cocoa.h>

#include "../ui/WebEditor.h"
#include "PrecisionAU.h"
#ifndef PRECISION_AU_VIEW_DESC
#define PRECISION_AU_VIEW_DESC "FCP PRECISION"
#endif

@interface PRECISION_AU_VIEW_CLASS_ID : NSObject <AUCocoaUIBase>
@end

@implementation PRECISION_AU_VIEW_CLASS_ID
- (unsigned)interfaceVersion { return 0; }
- (NSString*)description { return @PRECISION_AU_VIEW_DESC; }
- (NSView*)uiViewForAudioUnit:(AudioUnit)au withSize:(NSSize)size {
    void* core = nullptr;
    UInt32 sz = sizeof core;
    if (AudioUnitGetProperty(au, kPrecisionAUPropertyCore, kAudioUnitScope_Global, 0, &core, &sz) || !core) return nil;
    // 04/12: Logic Pro propone ~730 punti di larghezza: con quella misura l'interfaccia si stringeva (moduli "Ass...",
    // pulsanti EN / ? / tema tagliati). Una misura dell'host piu' piccola di quella dell'interfaccia non si usa piu'.
    double w = size.width >= kPrecisionEditorWidth ? size.width : kPrecisionEditorWidth;
    double h = size.height >= kPrecisionEditorHeight ? size.height : kPrecisionEditorHeight;
    void* v = precisionCreateEditor((precision::PluginCore*)core, precisionUiDir(), w, h);
    return (__bridge_transfer NSView*)v;  // la vista si stacca dal nucleo quando l'host la rilascia
}
@end
