#include "StylePresets.hpp"

std::vector<StyleConfig> const& getAllStylePresets() {
    static const std::vector<StyleConfig> presets = {
        // 1. i n j u r y (Azul eléctrico / Índigo profundo)
        { 0,  "i n j u r y",              "Parte 1", true, true, false, true, 1,
          { 3, 0, 35 },    { 29, 27, 208 }, { 126, 156, 255 }, { 0, 0, 0 },
          503, 1888, 1754, 1887, 1767 },

        // 2. Artemis 13 (Acero oscuro + Acento naranja/rojo)
        { 1,  "Artemis 13",               "Parte 1", true, true, false, true, 1,
          { 45, 45, 45 },  { 255, 136, 0 }, { 255, 40, 40 },   { 27, 27, 27 },
          503, 1888, 1757, 1820, 1764 },

        // 3. Thinking Space II (Vacío negro + Verde tóxico)
        { 2,  "Thinking Space II",        "Parte 1", true, true, false, true, 1,
          { 27, 27, 27 },  { 139, 255, 138 }, { 193, 255, 190 }, { 0, 0, 0 },
          503, 1888, 1754, 1887, 1679 },

        // 4. The Bloop - Parte 1 (Océano profundo azul/cian)
        { 3,  "The Bloop - Part 1",       "Parte 1", true, true, false, true, 1,
          { 10, 20, 62 },  { 1, 79, 198 },  { 0, 140, 255 },   { 9, 10, 14 },
          503, 1888, 1754, 1887, 508 },

        // 5. The Bloop - Parte 2 (Pulso abisal rojo/naranja)
        { 4,  "The Bloop - Part 2",       "Parte 2", true, true, false, true, 1,
          { 23, 41, 104 }, { 237, 0, 0 },   { 255, 125, 40 },  { 9, 10, 14 },
          503, 1888, 1766, 1889, 508 },

        // 6. andromeda - Parte 1 (Violeta cósmico)
        { 5,  "andromeda - Part 1",       "Parte 1", true, true, false, true, 1,
          { 25, 0, 100 },  { 153, 139, 255 }, { 180, 90, 255 }, { 0, 0, 0 },
          504, 1888, 1754, 1830, 508 },

        // 7. andromeda - Parte 2 (Núcleo brasa / rojo-naranja)
        { 6,  "andromeda - Part 2",       "Parte 2", true, true, false, true, 1,
          { 74, 9, 37 },   { 233, 69, 0 },  { 255, 90, 60 },   { 0, 0, 0 },
          503, 1888, 1753, 1853, 688 },

        // 8. No Survivors (Industrial gris + rojo)
        { 7,  "No Survivors",             "Parte 1", true, true, false, true, 1,
          { 69, 70, 70 },  { 197, 200, 200 }, { 255, 40, 40 }, { 94, 95, 96 },
          507, 1887, 1292, 1107, 500 },

        // 9. i want ya (Neón eléctrico sobre negro)
        { 8,  "i want ya",                "Parte 1", true, true, false, true, 1,
          { 20, 0, 55 },   { 0, 146, 255 }, { 82, 255, 160 },  { 0, 0, 0 },
          503, 1888, 1754, 1835, 1764 },

        // 10. Insaction - Parte 1 (Carmesí sangre)
        { 9,  "Insaction - Part 1",       "Parte 1", true, true, false, true, 1,
          { 40, 0, 0 },    { 255, 0, 0 },   { 255, 70, 50 },   { 0, 0, 0 },
          503, 1888, 1754, 1887, 1764 },

        // 11. Insaction - Parte 2 (Contraste blanco/negro)
        { 10, "Insaction - Part 2",       "Parte 2", true, true, false, true, 1,
          { 15, 15, 18 },  { 250, 250, 255 }, { 193, 255, 142 }, { 0, 0, 0 },
          504, 1888, 1753, 1886, 1767 }
    };
    return presets;
}

StyleConfig getPresetByIndex(int index) {
    auto const& all = getAllStylePresets();
    if (index < 0 || index >= static_cast<int>(all.size())) return all[0];
    return all[index];
}
