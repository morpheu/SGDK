PALETTE testPalette "tiles.png"

TILESET tilesPlain "tiles.png" NONE NONE
TILESET tilesOptimized "tiles.png" NONE ALL
TILESET tilesAplib "tiles.png" APLIB ALL
TILESET tilesLz4w "tiles.png" FAST ALL

TILEMAP mapPlain "tiles.png" tilesPlain NONE NONE
TILEMAP mapOptimized "tiles.png" tilesOptimized NONE ALL
TILEMAP mapAplib "tiles.png" tilesAplib APLIB ALL
TILEMAP mapLz4w "tiles.png" tilesLz4w FAST ALL

BIN dataAligned "data.bin" 256 512 90
BIN dataAplib "data.bin" 2 2 0 APLIB
BIN dataLz4w "data.bin" 2 2 0 FAST
