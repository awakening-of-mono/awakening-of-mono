namespace gamecore {

// Player spawn translation, applied each frame by runtime.h because the per-frame layout tick recomputes it from origin.
float g_playerSpawnWorld[3] = {0.0f, 0.0f, 0.0f};
int32_t g_playerSpawnSet = 0;

}  // namespace gamecore
