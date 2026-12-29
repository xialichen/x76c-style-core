#include <x76c/style/PaletteMapping.h>

#if __has_include(<x76c/style/widgets/PalettePreflight.h>) || defined(QT_WIDGETS_LIB)
#error "Core must not expose Widgets headers or link Qt Widgets"
#endif
