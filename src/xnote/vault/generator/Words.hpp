/**************************************************************\

 ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗██╗ █████╗
 ╚██╗██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██║██╔══██╗
  ╚███╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║██║███████║
  ██╔██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██║██╔══██║
 ██╔╝ ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║██║  ██║
 ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝╚═╝  ╚═╝

Edition:
##  @date 24/12/2026 by @author Tsukini

File Name:
##  @file Words.hpp

File Description:
##  Words of the passphrases (same list as the web page)
\**************************************************************/

#ifndef WORDS_H
    #define WORDS_H

    //----------------------------------------------------------------//
    /* INCLUDE */

    /* type */
    #include <string_view> // std::string_view
    #include <array>       // std::array

//----------------------------------------------------------------//
/* DEFINE */

// Words of the passphrases, the list of the web page (L.WORDS of web/js/views/vault/lib/00-logic.js)
inline constexpr std::array<std::string_view, 278> WORDS = {
    "acid", "acre", "aged", "also", "arch", "area", "atom", "aunt", "avid", "away", "axle", "bake", "bald", "band", "bark", "barn", "base", "bath", "bead", "beam", "bean", "bear",
    "beef", "bell", "belt", "bend", "bike", "bird", "blow", "blue", "boat", "body", "bold", "bolt", "bone", "book", "boot", "born", "bowl", "brew", "buck", "bulb", "bulk", "bump",
    "burn", "bush", "busy", "cabin", "cake", "calm", "camp", "cane", "cape", "card", "care", "cart", "cash", "cast", "cave", "cell", "chef", "chin", "chip", "city", "clam", "clay",
    "clip", "clock", "cloud", "club", "coal", "coat", "code", "coil", "coin", "cold", "comb", "cook", "cool", "cope", "copy", "cord", "core", "corn", "cost", "cove", "crab",
    "crew", "crop", "crow", "cube", "cuff", "curl", "dale", "damp", "dare", "dark", "dash", "data", "dawn", "deal", "dear", "deck", "deep", "deer", "desk", "dial", "dice", "diet",
    "dish", "dive", "dock", "dome", "door", "dose", "dove", "down", "draw", "drip", "drum", "duck", "dune", "dusk", "dust", "duty", "each", "earn", "east", "easy", "echo", "edge",
    "epic", "even", "ever", "exam", "face", "fact", "fade", "fair", "fall", "farm", "fast", "fawn", "feed", "feel", "fern", "file", "film", "find", "fine", "fire", "firm", "fish",
    "five", "flag", "flat", "flax", "flew", "flip", "flow", "foam", "fold", "folk", "font", "food", "foot", "fork", "form", "fort", "four", "fowl", "frog", "fuel", "full", "fund",
    "gale", "game", "gate", "gaze", "gear", "gift", "gild", "girl", "glad", "glow", "glue", "goat", "gold", "golf", "good", "gown", "grab", "gram", "gray", "grid", "grin", "grip",
    "grow", "gulf", "gust", "hair", "half", "hall", "hand", "hare", "harp", "hawk", "hazy", "heal", "heap", "heat", "helm", "herb", "hero", "hide", "high", "hill", "hint", "hive",
    "hold", "hole", "home", "hood", "hook", "hope", "horn", "hose", "host", "huge", "hull", "hunt", "hush", "idea", "inch", "iron", "isle", "jade", "jazz", "jolt", "jump", "jury",
    "just", "keen", "kelp", "kept", "kind", "king", "kite", "knit", "knot", "lake", "lamp", "land", "lane", "lark", "lava", "lawn", "lazy", "leaf", "lean", "lens", "lift", "lily",
    "lime", "link", "lion", "list", "lock", "loft", "long", "loom", "lost", "loud", "love", "luck", "lump", "lure", "lynx"
};

#endif /* WORDS_H */
