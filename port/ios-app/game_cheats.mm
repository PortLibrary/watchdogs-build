#import "game_cheats.h"

#include <cstring>

#include "../cheats.h"

namespace {
NSString* const kHint = @"Switches stay on until you turn them off or close the game.";

UIButton* CheatButton(const watchdogs::Cheat& cheat, void (^run)(void)) {
  UIButtonConfiguration* look = [UIButtonConfiguration filledButtonConfiguration];
  look.title = [NSString stringWithUTF8String:cheat.name];
  if (*cheat.note) {
    look.subtitle = [NSString stringWithUTF8String:cheat.note];
  }
  look.titleAlignment = UIButtonConfigurationTitleAlignmentLeading;
  look.baseForegroundColor = UIColor.whiteColor;
  look.baseBackgroundColor = [UIColor colorWithWhite:0.22 alpha:1];
  look.contentInsets = NSDirectionalEdgeInsetsMake(7, 11, 7, 8);
  look.titlePadding = 1;
  look.titleLineBreakMode = NSLineBreakByTruncatingTail;
  look.titleTextAttributesTransformer = ^(NSDictionary<NSAttributedStringKey, id>* text) {
    NSMutableDictionary* changed = [text mutableCopy];
    changed[NSFontAttributeName] = [UIFont systemFontOfSize:14 weight:UIFontWeightSemibold];
    return changed;
  };
  look.subtitleTextAttributesTransformer = ^(NSDictionary<NSAttributedStringKey, id>* text) {
    NSMutableDictionary* changed = [text mutableCopy];
    changed[NSFontAttributeName] = [UIFont systemFontOfSize:11];
    changed[NSForegroundColorAttributeName] = [UIColor colorWithWhite:0.72 alpha:1];
    return changed;
  };
  UIButton* button = [UIButton buttonWithConfiguration:look
                                         primaryAction:[UIAction actionWithHandler:^(UIAction*) { run(); }]];
  button.contentHorizontalAlignment = UIControlContentHorizontalAlignmentLeading;
  [button.heightAnchor constraintGreaterThanOrEqualToConstant:48].active = YES;
  return button;
}

UIView* CheatSwitch(size_t index) {
  const watchdogs::Cheat& cheat = watchdogs::Cheats()[index];
  UILabel* name = [UILabel new];
  name.text = [NSString stringWithUTF8String:cheat.name];
  name.font = [UIFont systemFontOfSize:14 weight:UIFontWeightSemibold];
  name.textColor = UIColor.whiteColor;
  name.numberOfLines = 2;
  UIStackView* words = [[UIStackView alloc] initWithArrangedSubviews:@[name]];
  words.axis = UILayoutConstraintAxisVertical;
  words.spacing = 1;
  if (*cheat.note) {
    UILabel* note = [UILabel new];
    note.text = [NSString stringWithUTF8String:cheat.note];
    note.font = [UIFont systemFontOfSize:11];
    note.textColor = [UIColor colorWithWhite:0.72 alpha:1];
    note.numberOfLines = 2;
    [words addArrangedSubview:note];
  }
  UISwitch* toggle = [UISwitch new];
  toggle.on = watchdogs::CheatIsOn(index);
  toggle.accessibilityLabel = name.text;
  [toggle setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
  [toggle setContentCompressionResistancePriority:UILayoutPriorityRequired
                                          forAxis:UILayoutConstraintAxisHorizontal];
  [toggle addAction:[UIAction actionWithHandler:^(UIAction* action) {
            watchdogs::SetCheat(index, static_cast<UISwitch*>(action.sender).on);
          }]
      forControlEvents:UIControlEventValueChanged];
  UIStackView* row = [[UIStackView alloc] initWithArrangedSubviews:@[words, toggle]];
  row.alignment = UIStackViewAlignmentCenter;
  row.spacing = 8;
  row.layoutMarginsRelativeArrangement = YES;
  row.directionalLayoutMargins = NSDirectionalEdgeInsetsMake(6, 11, 6, 10);
  row.backgroundColor = [UIColor colorWithWhite:0.16 alpha:1];
  row.layer.cornerRadius = 9;
  [row.heightAnchor constraintGreaterThanOrEqualToConstant:48].active = YES;
  return row;
}
}  // namespace

@implementation GameCheatsPanel {
  UIView* _card;
  UILabel* _status;
  NSString* _last;  // the gift last asked for
  watchdogs::CheatState _shown;
  void (^_close)(void);
}

- (instancetype)initWithClose:(void (^)(void))close {
  if (!(self = [super initWithFrame:CGRectZero])) {
    return nil;
  }
  _close = [close copy];
  _shown = watchdogs::CheatState::kIdle;
  self.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
  self.accessibilityViewIsModal = YES;

  _card = [UIView new];
  _card.translatesAutoresizingMaskIntoConstraints = NO;
  _card.backgroundColor = [UIColor colorWithWhite:0.085 alpha:0.94];
  _card.layer.cornerRadius = 18;
  [self addSubview:_card];

  UILabel* title = [UILabel new];
  title.text = @"Cheats";
  title.font = [UIFont preferredFontForTextStyle:UIFontTextStyleTitle2];
  title.accessibilityTraits |= UIAccessibilityTraitHeader;
  UIButton* done = [UIButton systemButtonWithImage:[UIImage systemImageNamed:@"xmark"]
                                            target:nil action:nullptr];
  done.accessibilityLabel = @"Close Cheats";
  [done addAction:[UIAction actionWithHandler:^(UIAction*) { close(); }]
      forControlEvents:UIControlEventTouchUpInside];
  UIStackView* header = [[UIStackView alloc] initWithArrangedSubviews:@[title, done]];
  header.translatesAutoresizingMaskIntoConstraints = NO;
  header.alignment = UIStackViewAlignmentCenter;
  [_card addSubview:header];

  _status = [UILabel new];
  _status.translatesAutoresizingMaskIntoConstraints = NO;
  _status.font = [UIFont systemFontOfSize:12];
  _status.textColor = [UIColor colorWithWhite:0.75 alpha:1];
  _status.numberOfLines = 2;
  _status.text = kHint;
  [_card addSubview:_status];

  UIScrollView* scroll = [UIScrollView new];
  scroll.translatesAutoresizingMaskIntoConstraints = NO;
  scroll.indicatorStyle = UIScrollViewIndicatorStyleWhite;
  [_card addSubview:scroll];
  UIStackView* rows = [UIStackView new];
  rows.translatesAutoresizingMaskIntoConstraints = NO;
  rows.axis = UILayoutConstraintAxisVertical;
  rows.spacing = 7;
  [scroll addSubview:rows];

  __weak GameCheatsPanel* weakPanel = self;
  const auto cheats = watchdogs::Cheats();
  const char* section = "";
  UIStackView* pair = nil;
  for (size_t i = 0; i < cheats.size(); ++i) {
    if (std::strcmp(section, cheats[i].section) != 0) {
      section = cheats[i].section;
      pair = nil;
      UILabel* heading = [UILabel new];
      heading.text = [NSString stringWithUTF8String:section];
      heading.font = [UIFont systemFontOfSize:13 weight:UIFontWeightSemibold];
      heading.textColor = [UIColor colorWithWhite:0.65 alpha:1];
      heading.accessibilityTraits |= UIAccessibilityTraitHeader;
      if (rows.arrangedSubviews.count) {
        [rows setCustomSpacing:14 afterView:rows.arrangedSubviews.lastObject];
      }
      [rows addArrangedSubview:heading];
    }
    if (cheats[i].is_switch) {
      [rows addArrangedSubview:CheatSwitch(i)];
      continue;
    }
    UIButton* button = CheatButton(cheats[i], ^{ [weakPanel run:i]; });
    if (pair) {
      [pair removeArrangedSubview:pair.arrangedSubviews.lastObject];  // the empty half
      [pair.subviews.lastObject removeFromSuperview];
      [pair addArrangedSubview:button];
      pair = nil;
    } else {
      pair = [[UIStackView alloc] initWithArrangedSubviews:@[button, [UIView new]]];
      pair.spacing = 7;
      pair.distribution = UIStackViewDistributionFillEqually;
      [rows addArrangedSubview:pair];
    }
  }

  const auto safe = self.safeAreaLayoutGuide;
  NSLayoutConstraint* width = [_card.widthAnchor constraintEqualToConstant:430];
  width.priority = UILayoutPriorityDefaultHigh;
  [NSLayoutConstraint activateConstraints:@[
    [_card.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-8],
    [_card.topAnchor constraintEqualToAnchor:safe.topAnchor constant:8],
    [_card.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor constant:-8],
    [_card.widthAnchor constraintLessThanOrEqualToAnchor:safe.widthAnchor multiplier:0.62],
    width,
    [header.leadingAnchor constraintEqualToAnchor:_card.leadingAnchor constant:16],
    [header.trailingAnchor constraintEqualToAnchor:_card.trailingAnchor constant:-8],
    [header.topAnchor constraintEqualToAnchor:_card.topAnchor constant:6],
    [done.widthAnchor constraintEqualToConstant:44],
    [done.heightAnchor constraintEqualToConstant:44],
    [_status.leadingAnchor constraintEqualToAnchor:header.leadingAnchor],
    [_status.trailingAnchor constraintEqualToAnchor:_card.trailingAnchor constant:-16],
    [_status.topAnchor constraintEqualToAnchor:header.bottomAnchor constant:-4],
    [scroll.leadingAnchor constraintEqualToAnchor:header.leadingAnchor],
    [scroll.trailingAnchor constraintEqualToAnchor:_card.trailingAnchor constant:-16],
    [scroll.topAnchor constraintEqualToAnchor:_status.bottomAnchor constant:10],
    [scroll.bottomAnchor constraintEqualToAnchor:_card.bottomAnchor constant:-10],
    [rows.leadingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.leadingAnchor],
    [rows.trailingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.trailingAnchor],
    [rows.topAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.topAnchor],
    [rows.bottomAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.bottomAnchor],
    [rows.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor],
  ]];
  return self;
}

- (void)run:(size_t)index {
  _last = [NSString stringWithUTF8String:watchdogs::Cheats()[index].name];
  _shown = watchdogs::CheatState::kIdle;
  watchdogs::RunCheat(index);
  [self refresh];
}

- (void)refresh {
  const watchdogs::CheatState state = watchdogs::GetCheatState();
  if (!_last || state == _shown) {
    return;
  }
  _shown = state;
  switch (state) {
    case watchdogs::CheatState::kIdle:
      _status.text = kHint;
      break;
    case watchdogs::CheatState::kWaiting:
      _status.text = [_last stringByAppendingString:@"…"];
      break;
    case watchdogs::CheatState::kDone:
      _status.text = [_last stringByAppendingString:@": done."];
      break;
    case watchdogs::CheatState::kNotNow:
      _status.text = [_last stringByAppendingString:
          @": not possible now. This works while you play, not in menus, films or while loading."];
      break;
  }
}

// A tap beside the list closes it.
- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  if (!CGRectContainsPoint(_card.frame, [touches.anyObject locationInView:self])) {
    _close();
  }
}
@end
