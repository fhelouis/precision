-- FCP PRECISION: prova di retrocompatibilita' in REAPER (sessioni vere, VST3 e AU).
-- Variabili d'ambiente:
--   PRECISION_DAW_MODE  = crea | verifica
--   PRECISION_DAW_DIR   = cartella della sessione (progetto .rpp e file dei valori)
-- crea:     progetto nuovo con PRECISION VST3 (traccia 1) e AU (traccia 2), parametri impostati, salvato in
--           DIR/precision-1.5.0.rpp; scrive DIR/valori-attesi.txt (nome, valore normalizzato, valore leggibile)
-- verifica: il progetto e' gia' aperto (passato sulla riga di comando); scrive DIR/valori-letti.txt
-- In entrambi i casi REAPER si chiude alla fine.
local mode = os.getenv("PRECISION_DAW_MODE") or "crea"
local dir = os.getenv("PRECISION_DAW_DIR") or "/tmp"

-- parametri cambiati nella sessione (nome inglese esposto all'host -> valore normalizzato 0..1)
local SET = {
  ["Input gain"] = 0.583,
  ["Glue (0 out, 1 on, 2 off)"] = 0.5,
  ["Glue threshold"] = 0.55,
  ["Glue ratio"] = 0.12,
  ["Color (0 out, 1 on, 2 off)"] = 0.5,
  ["Color drive"] = 0.42,
  ["Passive EQ (0 out, 1 on, 2 off)"] = 0.5,
  ["Passive EQ low boost"] = 0.25,
  ["Passive EQ low freq"] = 0.35,
  ["Passive EQ high boost"] = 0.3,
  ["De-esser (0 out, 1 on, 2 off)"] = 0.5,
  ["De-esser amount"] = 0.7,
  ["Clipper (0 out, 1 on, 2 off)"] = 0.5,
  ["Clipper gain"] = 0.12,
  ["Stereo width"] = 0.58,
  ["Gain"] = 0.4,
  ["Limiter release"] = 0.2,
}

local function dump(path)
  local f = io.open(path, "w")
  for t = 0, reaper.CountTracks(0) - 1 do
    local tr = reaper.GetTrack(0, t)
    for fx = 0, reaper.TrackFX_GetCount(tr) - 1 do
      local _, fxname = reaper.TrackFX_GetFXName(tr, fx, "")
      local n = reaper.TrackFX_GetNumParams(tr, fx)
      f:write(string.format("FX\t%d\t%s\t%d\n", t, fxname, n))
      for p = 0, n - 1 do
        local _, pname = reaper.TrackFX_GetParamName(tr, fx, p, "")
        local v = reaper.TrackFX_GetParamNormalized(tr, fx, p)
        local _, fv = reaper.TrackFX_GetFormattedParamValue(tr, fx, p, "")
        f:write(string.format("%d\t%s\t%.6f\t%s\n", t, pname, v, fv))
      end
    end
  end
  f:close()
end

if mode == "crea" then
  -- REAPER parte con -new: progetto vuoto
  local names = { "VST3:FCP PRECISION (FCP Plugins)", "AU:FCP Plugins: FCP PRECISION" }
  for i, fxn in ipairs(names) do
    reaper.InsertTrackAtIndex(i - 1, true)
    local tr = reaper.GetTrack(0, i - 1)
    reaper.GetSetMediaTrackInfo_String(tr, "P_NAME", (i == 1) and "PRECISION VST3" or "PRECISION AU", true)
    local fx = reaper.TrackFX_AddByName(tr, fxn, false, -1)
    if fx >= 0 then
      reaper.TrackFX_Show(tr, fx, 2) -- chiude la finestra flottante
      for p = 0, reaper.TrackFX_GetNumParams(tr, fx) - 1 do
        local _, pname = reaper.TrackFX_GetParamName(tr, fx, p, "")
        if SET[pname] then reaper.TrackFX_SetParamNormalized(tr, fx, p, SET[pname]) end
      end
    end
  end
  dump(dir .. "/valori-attesi.txt")
  reaper.Main_SaveProjectEx(0, dir .. "/precision-1.5.0.rpp", 0)
else
  dump(dir .. "/valori-letti.txt")
end
reaper.Main_OnCommand(40004, 0) -- esci
