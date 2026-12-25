/* thing, x, z, turn, size, height, narrower: see Spot in homes.c. Doors are at z = 3 near x = -0.5 (small square), at -2.1, 2.1 (round), and at z = 4.5 near x = -1.75 (large). */
{   /* small and square: walls at 3 to each side */
    {{RUG, 0.3f, 0.3f, 0, 0.75f}, {BARREL, -2.5f, -2.45f}, {BARREL, -1.7f, -2.5f, 1.2f, 0.9f}, {KEG, -2.45f, -1.6f, 0.3f}, {SACKS, -2.2f, 1.0f, 1.5707963f, 0.9f}, {LANTERN, -1.0f, -1.0f, 0, 0.7f, 2.1f}, {PLANT, -2.5f, 2.4f, 0, 0.7f}},
    {{MAT, 0.3f, 0.2f, 0, 0.8f}, {POTS, -2.3f, -1.2f, 1.5707963f, 0.8f}, {POT, -2.4f, 0.8f, 0, 1.2f}, {POT, -2.35f, 1.5f, 1, 0.8f}, {PLANT, -2.4f, -2.5f, 0, 0.8f}, {LANTERN, -1.2f, 0.6f, 0, 0.7f, 2.1f}, {BARREL, -2.5f, 2.4f, 0, 0.9f}},
    {{RUG, -2.0f, -0.6f, 1.5707963f, 0.9f, 0, 0.5f}, {SACKS, -2.3f, 2.2f, 2.2f, 0.7f}, {POT, -2.5f, -2.5f, 0, 1.3f}, {LANTERN, -1.5f, -1.8f, 0, 0.7f, 2.1f}, {PLANT, -2.5f, 1.2f, 0, 0.6f}, {STOOL, -0.9f, 0.4f, 2.0f}},
    {{WASHING, -1.9f, 0, 1.5707963f, 0.75f}, {BARREL, -2.4f, -2.4f}, {KEG, -1.6f, -2.45f, 1.4f}, {RUG, 0.4f, 0.2f, 0, 0.7f}, {LANTERN, 0.2f, -1.6f, 0, 0.7f, 2.1f}, {POTS, -2.4f, 1.6f, 1.5707963f, 0.6f}},
    {{RUG, 0.6f, -1.0f, 1.5707963f, 0.8f}, {LANTERN, 0.1f, -1.0f, 0, 0.8f, 2.2f}, {SACKS, -2.3f, 0.9f, 1.5707963f, 0.9f}, {POTS, -2.4f, -1.2f, 1.5707963f, 0.75f}, {BARREL, -2.5f, -2.5f}, {BARREL, 2.0f, -2.5f, 1}, {KEG, 1.1f, -2.5f, 1.4f}, {PLANT, -2.5f, 2.4f, 0, 0.7f}},
},
{   /* round */
    {{RUG, 0, 0, 0.785f, 0.75f}, {BARREL, -2.4f, -1.2f}, {BARREL, -1.9f, -1.9f, 1, 0.9f}, {SACKS, -2.5f, 0.2f, 1.5707963f, 0.8f}, {LANTERN, -0.8f, -0.6f, 0, 0.7f, 2.1f}, {PLANT, -0.7f, -2.6f, 0, 0.7f}},
    {{MAT, 0, 0, 0.785f, 0.8f}, {POTS, -2.0f, -1.6f, 0.8f, 0.7f}, {POT, -2.7f, -0.3f, 0, 1.2f}, {POT, -0.6f, -2.6f, 0, 0.9f}, {LANTERN, -1.0f, 0, 0, 0.7f, 2.1f}, {PLANT, 0.4f, 2.6f, 0, 0.7f}},
    {{RUG, -1.7f, -0.9f, 0.6f, 0.9f, 0, 0.5f}, {POT, -2.6f, 0.6f, 0, 1.2f}, {KEG, -0.4f, -2.5f, 1.4f}, {LANTERN, -1.2f, -1.4f, 0, 0.7f, 2.1f}, {SACKS, 0.6f, 2.5f, 3.1f, 0.6f}, {STOOL, -0.6f, 0.4f, 2.4f}},
    {{RUG, 0, 0, 0, 0.75f}, {BARREL, -2.5f, -0.9f}, {POTS, -1.6f, -2.0f, 0.6f, 0.65f}, {PLANT, -2.6f, 0.4f, 0, 0.7f}, {LANTERN, -0.8f, -0.6f, 0, 0.7f, 2.1f}, {POT, 0.5f, 2.6f, 0, 1.0f}},
},
{   /* large: walls at 4.5, the camera in the corner at x and -z */
    {{RUG, 0, -1.0f, 1.5707963f, 1.1f}, {BARREL, -4.0f, -3.9f}, {BARREL, -3.1f, -4.0f, 1, 0.9f}, {SACKS, -3.8f, -1.6f, 1.5707963f}, {POTS, -3.8f, 1.2f, 1.5707963f, 0.9f}, {LANTERN, 0, -1.0f, 0, 0.8f, 2.3f}, {LANTERN, -3.2f, 2.0f, 0, 0.7f, 2.2f}, {PLANT, -3.9f, 3.9f, 0, 0.9f}, {POT, 0.6f, 3.9f, 0, 1.4f}, {TABLE, 2.0f, 3.8f}},
    {{MAT, 0, -1.0f, 0, 1.1f}, {WASHING, -3.4f, -0.4f, 1.5707963f, 0.9f}, {KEG, -4.0f, -3.8f, 0.4f}, {BARREL, -3.2f, -4.0f}, {PLANT, -3.9f, 3.9f, 0, 0.9f}, {LANTERN, 0, -1.0f, 0, 0.8f, 2.3f}, {LANTERN, -2.8f, 2.4f, 0, 0.7f, 2.2f}, {SACKS, 1.2f, 3.8f, 3.1415927f}, {POT, -3.9f, 2.6f, 0, 1.4f}},
    {{RUG, -3.3f, -2.6f, 1.5707963f, 1, 0, 0.5f}, {RUG, -3.3f, -0.4f, 1.5707963f, 1, 0, 0.5f}, {POT, -4.0f, -3.9f, 0, 1.4f}, {LANTERN, -2.8f, -1.4f, 0, 0.8f, 2.3f}, {MAT, 0.2f, -1.0f, 0, 1.1f}, {LANTERN, 0.6f, 2.4f, 0, 0.7f, 2.2f}, {TABLE, 0.8f, 3.9f}, {POTS, -3.9f, 1.8f, 1.5707963f, 0.8f}, {PLANT, -3.9f, 3.9f, 0, 0.9f}, {BARREL, 2.4f, 3.9f}},
    {{MAT, 0, -1.0f, 0, 1.1f}, {LANTERN, 0, -1.0f, 0, 0.8f, 2.3f}, {SACKS, -3.8f, -3.0f, 1.5707963f}, {SACKS, -3.8f, -0.6f, 1.5707963f}, {BARREL, -3.9f, 1.3f}, {BARREL, -4.0f, 2.1f, 1}, {KEG, -3.2f, 1.8f, 0.5f}, {LANTERN, -3.0f, 1.5f, 0, 0.7f, 2.2f}, {POTS, 1.2f, 3.9f, 0, 0.9f}, {PLANT, -3.9f, 3.9f, 0, 0.9f}},
},
