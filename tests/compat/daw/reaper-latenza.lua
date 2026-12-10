-- FCP PRECISION: compensazione della latenza delle istanze in REAPER vero (docs/beta/ISTANZE.md), senza mouse.
-- Traccia a N canali con PRECISION; si mettono nella catena Clipper 2 e Saturation 2 (+16 campioni ciascuna),
-- si aspetta che il plugin avvisi REAPER del cambio di latenza (timer del plugin), poi render del master.
-- Se REAPER ha ricevuto la latenza nuova, il render e' allineato al motore (scarto 0 in confronta-render.py).
-- Scrive DIR/latenza-<tag>.txt: latenza (PDC) letta da REAPER prima e dopo l'aggiunta delle istanze.
-- Variabili d'ambiente come reaper-render.lua (PRECISION_RENDER_DIR, PRECISION_RENDER_FX, PRECISION_RENDER_TAG).
local dir = os.getenv("PRECISION_RENDER_DIR") or "/tmp"
local fxn = os.getenv("PRECISION_RENDER_FX") or "VST3:FCP PRECISION (FCP Plugins)"
local tag = os.getenv("PRECISION_RENDER_TAG") or "vst3"
local log = io.open(dir .. "/latenza-" .. tag .. ".txt", "w")
local SET = { ["Clipper 2 (0 out, 1 on, 2 off)"] = 0.5, ["Saturation 2 (0 out, 1 on, 2 off)"] = 0.5 }
local sizes, k, tr, fx, t0, before = { 2, 6 }, 0, nil, -1, 0, ""

local function pdc()
  local ok, v = reaper.TrackFX_GetNamedConfigParm(tr, fx, "pdc")
  return ok and v or "?"
end

local function start()
  k = k + 1
  local n = sizes[k]
  for t = reaper.CountTracks(0) - 1, 0, -1 do reaper.DeleteTrack(reaper.GetTrack(0, t)) end
  reaper.InsertTrackAtIndex(0, true)
  tr = reaper.GetTrack(0, 0)
  reaper.SetMediaTrackInfo_Value(tr, "I_NCHAN", n)
  reaper.SetMediaTrackInfo_Value(reaper.GetMasterTrack(0), "I_NCHAN", n)
  reaper.SetOnlyTrackSelected(tr)
  reaper.SetEditCurPos(0, false, false)
  reaper.InsertMedia(dir .. "/in-" .. n .. ".wav", 0)
  fx = reaper.TrackFX_AddByName(tr, fxn, false, -1)
  reaper.TrackFX_Show(tr, fx, 2)
  before = pdc()
  for p = 0, reaper.TrackFX_GetNumParams(tr, fx) - 1 do
    local _, name = reaper.TrackFX_GetParamName(tr, fx, p, "")
    if SET[name] then reaper.TrackFX_SetParamNormalized(tr, fx, p, SET[name]) end
  end
  t0 = reaper.time_precise()
end

local function render()
  local n = sizes[k]
  log:write(string.format("%d\tpdc_prima=%s\tpdc_dopo=%s\n", n, before, pdc()))
  reaper.GetSetProjectInfo(0, "RENDER_SETTINGS", 0, true)
  reaper.GetSetProjectInfo(0, "RENDER_BOUNDSFLAG", 1, true)
  reaper.GetSetProjectInfo(0, "RENDER_CHANNELS", n, true)
  reaper.GetSetProjectInfo(0, "RENDER_SRATE", 48000, true)
  reaper.GetSetProjectInfo(0, "RENDER_TAILFLAG", 0, true)
  reaper.GetSetProjectInfo_String(0, "RENDER_FILE", dir, true)
  reaper.GetSetProjectInfo_String(0, "RENDER_PATTERN", "lat-" .. tag .. "-" .. n, true)
  reaper.GetSetProjectInfo_String(0, "RENDER_FORMAT", "ZXZhdyAAAA==", true)
  reaper.Main_OnCommand(42230, 0)
  log:flush()
end

-- un secondo e mezzo fra il cambio dei parametri e il render: il timer del plugin avvisa REAPER del cambio
local function loop()
  if reaper.time_precise() - t0 < 1.5 then reaper.defer(loop) return end
  render()
  if k < #sizes then start(); reaper.defer(loop) return end
  log:write("FINE\n"); log:close()
  reaper.Main_SaveProjectEx(0, dir .. "/latenza-" .. tag .. ".rpp", 0)
  reaper.Main_OnCommand(40004, 0)
end
start(); reaper.defer(loop)
