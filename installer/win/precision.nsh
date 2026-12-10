; FCP PRECISION - parte personalizzata del setup Windows (electron-builder, NSIS), 04/12/2026.
; - plugin VST3 nella cartella comune C:\Program Files\Common Files\VST3 (tutte le DAW la controllano);
; - modello della voce (HTDemucs, 84 MB) una volta sola in C:\ProgramData\FCP PRECISION, per app e plugin;
; - alla fine propone FCP Factory (installer nella cartella di installazione), niente domanda negli aggiornamenti silenziosi.
!macro customInstall
  SetShellVarContext all
  CreateDirectory "$COMMONFILES64\VST3"
  RMDir /r "$COMMONFILES64\VST3\FCP PRECISION.vst3"
  CopyFiles /SILENT "$INSTDIR\resources\FCP PRECISION.vst3" "$COMMONFILES64\VST3"
  ; PRECISION Suite (1.6): ogni modulo, il Meter e le viste come VST3 separati
  RMDir /r "$COMMONFILES64\VST3\PRECISION Input.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION MS EQ.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Equalizer.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Passive EQ.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION De-esser.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Dynamics.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Colour Compressor.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Transient.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Saturator.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Stereo.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Clipper.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Glue Compressor.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Limiter.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Meter.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Spectrum.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Spectrogram.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Sonogram.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Waveform.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Loudness.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Stereo Scope.vst3"
  CopyFiles /SILENT "$INSTDIR\resources\suite\*.*" "$COMMONFILES64\VST3"
  CreateDirectory "$APPDATA\FCP PRECISION"
  CopyFiles /SILENT "$INSTDIR\resources\demucs-vocals.fcpm" "$APPDATA\FCP PRECISION"
  CopyFiles /SILENT "$INSTDIR\resources\LICENSE-DEMUCS.txt" "$APPDATA\FCP PRECISION"
  IfSilent fcpFactoryDone
  IfFileExists "$INSTDIR\FCP-Factory-win-setup.exe" 0 fcpFactoryDone
  MessageBox MB_YESNO|MB_ICONQUESTION "Install FCP Factory too? It is the free app to download and update all FCP software, manuals, patches and tutorials.$\r$\n$\r$\nInstallare anche FCP Factory? È l'app gratuita per scaricare e aggiornare tutti i software FCP, i manuali, le patch e i tutorial." IDNO fcpFactoryDone
  Exec '"$INSTDIR\FCP-Factory-win-setup.exe"'
  fcpFactoryDone:
!macroend

!macro customUnInstall
  SetShellVarContext all
  RMDir /r "$COMMONFILES64\VST3\FCP PRECISION.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Input.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION MS EQ.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Equalizer.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Passive EQ.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION De-esser.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Dynamics.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Colour Compressor.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Transient.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Saturator.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Stereo.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Clipper.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Glue Compressor.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Limiter.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Meter.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Spectrum.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Spectrogram.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Sonogram.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Waveform.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Loudness.vst3"
  RMDir /r "$COMMONFILES64\VST3\PRECISION Stereo Scope.vst3"
  Delete "$APPDATA\FCP PRECISION\demucs-vocals.fcpm"
  Delete "$APPDATA\FCP PRECISION\LICENSE-DEMUCS.txt"
  RMDir "$APPDATA\FCP PRECISION"
!macroend
