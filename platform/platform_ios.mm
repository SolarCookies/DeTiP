#include "platform/platform_ios.h"

#import <UIKit/UIKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_video.h>

#include "platform/platform_log.h"
#include "platform/platform_window.h"

@interface DetipFilePicker : NSObject <UIDocumentPickerDelegate>
@property(nonatomic, assign) void (*answer)(std::string_view path);
@end

@implementation DetipFilePicker

- (void)documentPicker:(UIDocumentPickerViewController*)controller didPickDocumentsAtURLs:(NSArray<NSURL*>*)urls {
  NSURL* url = urls.firstObject;
  if (url == nil || self.answer == nullptr) return;
  // Never given back: the installer reads the file for as long as it runs.
  if (![url startAccessingSecurityScopedResource]) detip::native::platform::LogInfo("platform: the chosen file needs no leave to be read");
  self.answer(url.fileSystemRepresentation);
}

@end

namespace detip::native::platform {

void IosShowFilePicker(const Window& parent, void (*answer)(std::string_view path)) {
  static DetipFilePicker* const delegate = [[DetipFilePicker alloc] init];  // the picker does not keep its delegate
  delegate.answer = answer;
  const SDL_PropertiesID properties = SDL_GetWindowProperties(static_cast<SDL_Window*>(parent.SdlWindow()));
  UIWindow* const window = (__bridge UIWindow*)SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, nullptr);
  if (window == nil || window.rootViewController == nil) {
    LogWarn("platform: the file picker has no window to stand over");
    return;
  }
  // Any file: the system has a type for an .iso, but none for the first part of one cut into parts.
  UIDocumentPickerViewController* const picker = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:@[ UTTypeItem ] asCopy:NO];
  picker.delegate = delegate;
  picker.allowsMultipleSelection = NO;
  [window.rootViewController presentViewController:picker animated:YES completion:nil];
}

}  // namespace detip::native::platform
