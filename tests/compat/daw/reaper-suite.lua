-- FCP PRECISION Suite: render in REAPER vero delle edizioni (docs/beta/SUITE.md), senza mouse.
-- Per ogni edizione e per ogni file DIR/in-N.wav (N = 2 e 6 canali): traccia e master a N canali, l'edizione ai valori
-- predefiniti, render del master in WAV 32 bit float (DIR/<tag>-N.wav). Scrive DIR/suite-render.txt con i pin
-- d'ingresso/uscita e la latenza (PDC) che REAPER ha letto dal plugin, poi "FINE" e REAPER si chiude.
-- Variabili d'ambiente:
--   PRECISION_RENDER_DIR = cartella con i file in-N.wav
--   PRECISION_SUITE_FX   = elenco "tag=nome FX" separati da ";", es.
--                          "sat-vst3=VST3:PRECISION Saturator (FCP Plugins);sat-au=AU:FCP Plugins: PRECISION Saturator"
-- Uso: REAPER -nosplash -new reaper-suite.lua   (il confronto col motore: tests/compat/daw/confronta-suite.py)
local dir = os.getenv("PRECISION_RENDER_DIR") or "/tmp"
local list = os.getenv("PRECISION_SUITE_FX") or ""
local log = io.open(dir .. "/suite-render.txt", "w")

for item in string.gmatch(list, "[^;]+") do
  local tag, fxn = string.match(item, "^([^=]+)=(.+)$")
  for _, n in ipairs({ 2, 6 }) do
    for t = reaper.CountTracks(0) - 1, 0, -1 do reaper.DeleteTrack(reaper.GetTrack(0, t)) end
    reaper.InsertTrackAtIndex(0, true)
    local tr = reaper.GetTrack(0, 0)
    reaper.SetMediaTrackInfo_Value(tr, "I_NCHAN", n)
    reaper.SetMediaTrackInfo_Value(reaper.GetMasterTrack(0), "I_NCHAN", n)
    reaper.SetOnlyTrackSelected(tr)
    reaper.SetEditCurPos(0, false, false)
    reaper.InsertMedia(dir .. "/in-" .. n .. ".wav", 0)
    local fx = reaper.TrackFX_AddByName(tr, fxn, false, -1)
    local ok, ins, outs, pdc = false, -1, -1, "?"
    if fx >= 0 then
      ok, ins, outs = reaper.TrackFX_GetIOSize(tr, fx)
      local okp, v = reaper.TrackFX_GetNamedConfigParm(tr, fx, "pdc")
      if okp then pdc = v end
    end
    log:write(string.format("%s\t%d\tfx=%d\tpin_in=%d\tpin_out=%d\tpdc=%s\tparams=%d\n", tag, n, fx, ins or -1, outs or -1, pdc,
      fx >= 0 and reaper.TrackFX_GetNumParams(tr, fx) or -1))
    reaper.GetSetProjectInfo(0, "RENDER_SETTINGS", 0, true)      -- master mix
    reaper.GetSetProjectInfo(0, "RENDER_BOUNDSFLAG", 1, true)    -- tutto il progetto
    reaper.GetSetProjectInfo(0, "RENDER_CHANNELS", n, true)
    reaper.GetSetProjectInfo(0, "RENDER_SRATE", 48000, true)
    reaper.GetSetProjectInfo(0, "RENDER_TAILFLAG", 0, true)
    reaper.GetSetProjectInfo_String(0, "RENDER_FILE", dir, true)
    reaper.GetSetProjectInfo_String(0, "RENDER_PATTERN", tag .. "-" .. n, true)
    reaper.GetSetProjectInfo_String(0, "RENDER_FORMAT", "ZXZhdyAAAA==", true) -- WAV 32 bit float
    reaper.Main_OnCommand(42230, 0) -- render con le ultime impostazioni, chiude la finestra da solo
    log:flush()
  end
end
log:write("FINE\n")
log:close()
reaper.Main_SaveProjectEx(0, dir .. "/suite-render.rpp", 0) -- progetto salvato: all'uscita non chiede niente
reaper.Main_OnCommand(40004, 0) -- esci
