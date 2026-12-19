# Runtime Procedural Animation

I built this Skyrim SKSE plugin to add small weather reactions to the player's current third-person animation. It adjusts the arms and fingers at runtime, leaving the character's walk and run animations in place.

The player can shield their head from rain, shade their eyes, wipe their brow or fold their arms in falling snow. In snow, starting to move brings the left hand from the chest to the brow as the right arm resumes its normal swing. Standing still brings both arms back together.

The plugin uses the game's weather conditions. Other animations or plugins that control the same bones can affect the result, especially as gestures start or end.

See [build instructions](BUILD.md), [copyright](COPYRIGHT.md), [additional terms](ADDITIONAL_TERMS.md) and [third-party notices](THIRD_PARTY_NOTICES.md).
