# Accessibility rules for HTTraQt

HTTraQt aims at WCAG 2.2 level AA and EN 301 549. Every change to a window, dialog, `.ui` form or message must keep these rules. CI tests check rules 1 to 3, and a reviewer checks the others.

1. Every control that takes focus has an accessible name. A label names its field through a buddy. A button that shows only an icon or "..." gets `setAccessibleName`.
2. Every action works from the keyboard. Tab reaches every enabled control in reading order, and a page or dialog focuses its first field when it opens.
3. Text has a contrast of at least 4.5:1 with its background, in light and dark themes. Large text and focus frames need 3:1.
4. A control does not depend on dragging. When a splitter or a drag does something, a menu item or a button does it too.
5. Announce to screen readers a state change that the user did not cause. Examples are a pause, an error or the end of a mirror. Use `QAccessibleAnnouncementEvent`.
6. Colour, blinking or bold text is never the only cue. Text or an accessible name carries the same information.
7. Help is never only in a tooltip. A tooltip stays open while the pointer is on it, and Escape closes it.
8. An input error is shown where the user typed it. The message names the field, the bad value and what is allowed.
9. All text that is shown or spoken goes through `translate()`, with a key from httrack's `lang/` catalog. A new key is added to httrack first.
10. Test a new widget type or custom drawing with a screen reader before it ships. Orca on Linux is enough.
