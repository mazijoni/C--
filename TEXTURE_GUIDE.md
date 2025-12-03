# Minecraft World Generator - Texture Guide

## How to Add Your PNG Textures

The program now supports **3 ways** to load textures:

### Option 1: Single Texture Atlas (Best for Performance)
Create one PNG file with all blocks in a grid:

**File:** `textures/blocks.png`
**Size:** 256×256 pixels (or 512×512 for higher quality)
**Layout:** 16×16 grid of tiles

```
┌─────┬─────┬─────┬─────┬─────┬─────┬─────┬─────┐
│ Air │Grass│Dirt │Stone│Sand │Water│Rock │Snow │ Row 0
├─────┼─────┼─────┼─────┼─────┼─────┼─────┼─────┤
│ Ice │Wood │Leaf │Coal │Iron │Gold │Diam │     │ Row 1
└─────┴─────┴─────┴─────┴─────┴─────┴─────┴─────┘
```

**Tile Positions:**
- Position 0 (0,0): Air (invisible, not used)
- Position 1 (1,0): Grass
- Position 2 (2,0): Dirt
- Position 3 (3,0): Stone
- Position 4 (4,0): Sand
- Position 5 (5,0): Water
- Position 6 (6,0): Bedrock
- Position 7 (7,0): Snow
- Position 8 (0,1): Ice
- Position 9 (1,1): Wood
- Position 10 (2,1): Leaves
- Position 11 (3,1): Coal Ore
- Position 12 (4,1): Iron Ore
- Position 13 (5,1): Gold Ore
- Position 14 (6,1): Diamond Ore

### Option 2: Individual PNG Files
Place separate 16×16 PNG files in the textures folder:

```
textures/
├── grass.png       (16×16)
├── dirt.png        (16×16)
├── stone.png       (16×16)
├── sand.png        (16×16)
├── water.png       (16×16)
├── bedrock.png     (16×16)
├── snow.png        (16×16)
├── ice.png         (16×16)
├── wood.png        (16×16)
├── leaves.png      (16×16)
├── coal_ore.png    (16×16)
├── iron_ore.png    (16×16)
├── gold_ore.png    (16×16)
└── diamond_ore.png (16×16)
```

The program will automatically combine them into an atlas!

### Option 3: Procedural Textures (Automatic Fallback)
If no PNG files are found, the program generates simple colored textures automatically.

## Loading Priority
The program tries to load textures in this order:
1. **textures/blocks.png** (single atlas) ✓ Fastest
2. **textures/*.png** (individual files) ✓ Most flexible
3. **Procedural generation** ✓ Always works

## Tips for Best Results
- Use **PNG format** with alpha channel
- Keep textures **16×16 pixels** per block
- Use **nearest neighbor** filtering for pixel-art style
- For atlas: ensure it's exactly **256×256** or **512×512**
- Save with transparency if needed (water, ice, leaves)

## Where to Get Textures
- Create your own in any image editor
- Download Minecraft texture packs (convert to 16×16)
- Use pixel art tools like Aseprite or Piskel
- Find free game assets online

## Testing Your Textures
Just place your PNG file(s) in the `textures/` folder and run the program!
The console will show which textures were loaded successfully.
