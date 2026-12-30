# Page-lock

A standalone Tessera plugin that turns your Tessera screen into a PIN-protected lock screen. Entering the right code opens your chosen target page.

This plugin only handles page navigation after PIN verification—it does not control Home Assistant entities (use the existing entity lock plugin for that).

## Set up

1. Add the plugin to a screen in Tessera and build the screen once.
2. In **Layout**, place the **Page-lock** tile from the library's **Plugins** group on your home page.
3. In the inspector, select the target page to open after entering the right code.
4. Set a code of 4 to 8 digits.
5. In screen settings, configure **Navigation**:
   - **Back to home:** ON
   - **After:** Your choice
   - **Swipe between pages:** OFF
   - **Page buttons:** OFF
   - **Loop pages:** OFF
   - **Show home button:** OFF (or leave unchanged if your setup hides it automatically)

## Good to know


