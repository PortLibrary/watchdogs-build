#pragma once

#import <UIKit/UIKit.h>

// The cheats (cheats.h), over the right part of the screen: switches, then gifts and the time of day.
// The game goes on behind the list.
@interface GameCheatsPanel : UIView
- (instancetype)initWithClose:(void (^)(void))close;
- (void)refresh;  // shows what became of the last gift
@end
