-- FCP PRECISION: render multicanale in REAPER vero (docs/beta/RENDER-MULTICANALE.md, punto 1), senza mouse.
-- Per ogni file DIR/in-N.wav (N = 2, 4, 6, 8, 12 canali): traccia e master a N canali, PRECISION ai valori
-- predefiniti, render del master in WAV 32 bit float (DIR/out-<tag>-N.wav). Scrive DIR/render-<tag>.txt con
-- i pin d'ingresso/uscita che REAPER ha dato al plugin. Poi REAPER si chiude.
-- Variabili d'ambiente:
--   PRECISION_RENDER_DIR = cartella con i file in-N.wav
--   PRECISION_RENDER_FX  = "VST3:FCP PRECISION (FCP Plugins)" oppure "AU:FCP Plugins: FCP PRECISION"
--   PRECISION_RENDER_TAG = vst3 | au (nome dei file d'uscita)
-- Uso: REAPER -nosplash -new reaper-render.lua   (il confronto col motore: tests/compat/daw/confronta-render.py)
local dir = os.getenv("PRECISION_RENDER_DIR") or "/tmp"
local fxn = os.getenv("PRECISION_RENDER_FX") or "VST3:FCP PRECISION (FCP Plugins)"
local tag = os.getenv("PRECISION_RENDER_TAG") or "vst3"
local log = io.open(dir .. "/render-" .. tag .. ".txt", "w")

for _, n in ipairs({ 2, 4, 6, 8, 12 }) do
  for t = reaper.CountTracks(0) - 1, 0, -1 do reaper.DeleteTrack(reaper.GetTrack(0, t)) end
  reaper.InsertTrackAtIndex(0, true)
  local tr = reaper.GetTrack(0, 0)
  reaper.SetMediaTrackInfo_Value(tr, "I_NCHAN", n)
  reaper.SetMediaTrackInfo_Value(reaper.GetMasterTrack(0), "I_NCHAN", n)
  reaper.SetOnlyTrackSelected(tr)
  reaper.SetEditCurPos(0, false, false)
  reaper.InsertMedia(dir .. "/in-" .. n .. ".wav", 0)
  local fx = reaper.TrackFX_AddByName(tr, fxn, false, -1)
  local ok, ins, outs = false, -1, -1
  if fx >= 0 then
    reaper.TrackFX_Show(tr, fx, 2)
    ok, ins, outs = reaper.TrackFX_GetIOSize(tr, fx)
  end
  log:write(string.format("%d\tfx=%d\tpin_in=%d\tpin_out=%d\titems=%d\n", n, fx, ins or -1, outs or -1, reaper.CountMediaItems(0)))
  reaper.GetSetProjectInfo(0, "RENDER_SETTINGS", 0, true)      -- master mix
  reaper.GetSetProjectInfo(0, "RENDER_BOUNDSFLAG", 1, true)    -- tutto il progetto
  reaper.GetSetProjectInfo(0, "RENDER_CHANNELS", n, true)
  reaper.GetSetProjectInfo(0, "RENDER_SRATE", 48000, true)
  reaper.GetSetProjectInfo(0, "RENDER_TAILFLAG", 0, true)
  reaper.GetSetProjectInfo_String(0, "RENDER_FILE", dir, true)
  reaper.GetSetProjectInfo_String(0, "RENDER_PATTERN", "out-" .. tag .. "-" .. n, true)
  reaper.GetSetProjectInfo_String(0, "RENDER_FORMAT", "ZXZhdyAAAA==", true) -- WAV 32 bit float
  reaper.Main_OnCommand(42230, 0) -- render con le ultime impostazioni, chiude la finestra da solo
  log:flush()
end
log:write("FINE\n")
log:close()
reaper.Main_SaveProjectEx(0, dir .. "/render-" .. tag .. ".rpp", 0) -- progetto salvato: all'uscita non chiede niente
reaper.Main_OnCommand(40004, 0) -- esci
