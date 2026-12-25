-- Never runs: mod.json asks for mod API 3, and the game refuses a mod that needs a newer API than it provides.
log.error("api_future_probe ran: a mod asking for a newer mod API was loaded")
