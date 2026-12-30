# Accessibility rules for HTTraQt

HTTraQt aims at WCAG 2.2 AA and EN 301 549, except for reflow and target size. Every change to a window, dialog, `.ui` form or message must follow these rules. CI tests check rule 1 and part of rule 2, and a reviewer checks the rest.

1. Every control that takes focus has an accessible name. Give each field a buddy label. A button that shows only an icon or "..." gets `setAccessibleName`.
2. Every action works from the keyboard. Tab follows reading order through the enabled controls. A page opens with focus on its first field, if it has one.
3. Text has a contrast of at least 4.5:1 with its background, in light and dark themes. Large text (18 pt, or 14 pt bold) and focus frames need 3:1.
4. Every drag or splitter action also has a button or a menu item.
5. Announce state changes the user did not cause, such as a pause, an error or the end of a mirror. Use `QAccessibleAnnouncementEvent` (Qt 6.8) behind a version check.
6. Never use colour, blinking or bold as the only visible cue.
7. Never put help only in a tooltip.
8. Show an input error next to its field. Name the field, the bad value and the allowed values.
9. All shown or spoken text goes through `translate()`. Its English text must be in httrack's `lang/` catalogs, so add new text to httrack first.
10. Test a new widget type or custom drawing with Orca, and say so in the PR.
