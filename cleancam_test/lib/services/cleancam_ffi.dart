import 'dart:ffi';
import 'dart:io';
import 'package:ffi/ffi.dart';

// ═══════════════════════════════════════════════════════════════
// Native function signatures
// ═══════════════════════════════════════════════════════════════

// Camera
typedef CameraOpenN = Int32 Function();
typedef CameraOpenD = int Function();
typedef CameraStopN = Void Function();
typedef CameraStopD = void Function();
typedef CameraFlipN = Void Function();
typedef CameraFlipD = void Function();
typedef SetFlashN = Void Function(Int32 mode);
typedef SetFlashD = void Function(int mode);
typedef GetFlashN = Int32 Function();
typedef GetFlashD = int Function();
typedef SetZoomN = Void Function(Float level);
typedef SetZoomD = void Function(double level);
typedef GetZoomN = Float Function();
typedef GetZoomD = double Function();
typedef GetMaxZoomN = Float Function();
typedef GetMaxZoomD = double Function();
typedef SetExposureN = Void Function(Int32 ev);
typedef SetExposureD = void Function(int ev);
typedef FocusAtN = Void Function(Float x, Float y);
typedef FocusAtD = void Function(double x, double y);
typedef SetResN = Void Function(Int32 w, Int32 h);
typedef SetResD = void Function(int w, int h);
typedef GetIntN = Int32 Function();
typedef GetIntD = int Function();

// Recording
typedef StartRecN = Int32 Function(Pointer<Utf8> path);
typedef StartRecD = int Function(Pointer<Utf8> path);
typedef StopRecN = Void Function();
typedef StopRecD = void Function();

// Photo
typedef CapturePhotoN = Int32 Function(Pointer<Utf8> path);
typedef CapturePhotoD = int Function(Pointer<Utf8> path);

// Session
typedef SessionCreateN = Int32 Function(Pointer<Utf8> dir);
typedef SessionCreateD = int Function(Pointer<Utf8> dir);
typedef SessionMergeN = Int32 Function(Pointer<Utf8> output);
typedef SessionMergeD = int Function(Pointer<Utf8> output);
typedef SessionSetMaxN = Void Function(Int64 ms);
typedef SessionSetMaxD = void Function(int ms);
typedef SessionGetDurN = Int64 Function();
typedef SessionGetDurD = int Function();

// Editor
typedef EditorTrimN = Int32 Function(Pointer<Utf8> i, Pointer<Utf8> o, Int64 s, Int64 e);
typedef EditorTrimD = int Function(Pointer<Utf8> i, Pointer<Utf8> o, int s, int e);
typedef EditorSpeedN = Int32 Function(Pointer<Utf8> i, Pointer<Utf8> o, Float f);
typedef EditorSpeedD = int Function(Pointer<Utf8> i, Pointer<Utf8> o, double f);
typedef EditorMuteN = Int32 Function(Pointer<Utf8> i, Pointer<Utf8> o);
typedef EditorMuteD = int Function(Pointer<Utf8> i, Pointer<Utf8> o);
typedef EditorGetDurN = Int64 Function(Pointer<Utf8> path);
typedef EditorGetDurD = int Function(Pointer<Utf8> path);
typedef EditorGetDimN = Int32 Function(Pointer<Utf8> path);
typedef EditorGetDimD = int Function(Pointer<Utf8> path);

// Audio
typedef AudioStartN = Int32 Function(Int32 sr, Int32 ch);
typedef AudioStartD = int Function(int sr, int ch);

// Storage
typedef StorageSetThresholdN = Void Function(Int32 mb);
typedef StorageSetThresholdD = void Function(int mb);
typedef StorageIsLowN = Int32 Function(Pointer<Utf8> path);
typedef StorageIsLowD = int Function(Pointer<Utf8> path);


/// Consolidated FFI bindings for the CleanCam native library.
class CleanCamFFI {
  static CleanCamFFI? _instance;
  late final DynamicLibrary _lib;

  // Camera
  late final CameraOpenD cameraOpen;
  late final CameraStopD cameraStop;
  late final CameraFlipD cameraFlip;
  late final SetFlashD setFlash;
  late final GetFlashD getFlash;
  late final SetZoomD setZoom;
  late final GetZoomD getZoom;
  late final GetMaxZoomD getMaxZoom;
  late final SetExposureD setExposure;
  late final FocusAtD focusAt;
  late final SetResD setResolution;
  late final GetIntD getSensorOrientation;
  late final GetIntD isFrontCamera;

  // Recording
  late final StartRecD startRecording;
  late final StopRecD stopRecording;

  // Photo
  late final CapturePhotoD capturePhoto;

  // Session
  late final SessionCreateD sessionCreate;
  late final GetIntD sessionStartClip;
  late final StopRecD sessionStopClip;
  late final StopRecD sessionDeleteLastClip;
  late final GetIntD sessionGetClipCount;
  late final SessionGetDurD sessionGetTotalDurationMs;
  late final SessionMergeD sessionMerge;
  late final SessionSetMaxD sessionSetMaxDuration;
  late final StopRecD sessionDestroy;

  // Editor
  late final EditorTrimD editorTrim;
  late final EditorSpeedD editorChangeSpeed;
  late final EditorMuteD editorMuteVideo;
  late final EditorGetDurD editorGetDurationMs;
  late final EditorGetDimD editorGetWidth;
  late final EditorGetDimD editorGetHeight;

  // Audio
  late final AudioStartD audioStartRecording;
  late final StopRecD audioStopRecording;
  late final GetIntD audioIsRecording;

  // Storage utilities
  late final StorageSetThresholdD storageSetThreshold;
  late final StorageIsLowD storageIsLow;


  // Public wrapper methods for storage utilities
  void setStorageThreshold(int mb) {
    storageSetThreshold(mb);
  }

  bool isStorageLow(String path) {
    final ptr = path.toNativeUtf8();
    final result = storageIsLow(ptr) != 0;
    calloc.free(ptr);
    return result;
  }

  int startRecordingPath(String path) {
    final ptr = path.toNativeUtf8();
    final result = startRecording(ptr);
    calloc.free(ptr);
    return result;
  }

  int capturePhotoPath(String path) {
    final ptr = path.toNativeUtf8();
    final result = capturePhoto(ptr);
    calloc.free(ptr);
    return result;
  }



  CleanCamFFI._() {
    _lib = Platform.isAndroid
        ? DynamicLibrary.open("libcleancam.so")
        : DynamicLibrary.process();

    // Camera
    cameraOpen = _lib.lookupFunction<CameraOpenN, CameraOpenD>('camera_open');
    cameraStop = _lib.lookupFunction<CameraStopN, CameraStopD>('camera_stop');
    cameraFlip = _lib.lookupFunction<CameraFlipN, CameraFlipD>('camera_flip');
    setFlash = _lib.lookupFunction<SetFlashN, SetFlashD>('camera_set_flash');
    getFlash = _lib.lookupFunction<GetFlashN, GetFlashD>('camera_get_flash');
    setZoom = _lib.lookupFunction<SetZoomN, SetZoomD>('camera_set_zoom');
    getZoom = _lib.lookupFunction<GetZoomN, GetZoomD>('camera_get_zoom');
    getMaxZoom = _lib.lookupFunction<GetMaxZoomN, GetMaxZoomD>('camera_get_max_zoom');
    setExposure = _lib.lookupFunction<SetExposureN, SetExposureD>('camera_set_exposure');
    focusAt = _lib.lookupFunction<FocusAtN, FocusAtD>('camera_focus_at');
    setResolution = _lib.lookupFunction<SetResN, SetResD>('camera_set_resolution');
    getSensorOrientation = _lib.lookupFunction<GetIntN, GetIntD>('camera_get_sensor_orientation');
    isFrontCamera = _lib.lookupFunction<GetIntN, GetIntD>('camera_is_front');

    // Recording
    startRecording = _lib.lookupFunction<StartRecN, StartRecD>('camera_start_recording');
    stopRecording = _lib.lookupFunction<StopRecN, StopRecD>('camera_stop_recording');

    // Photo
    capturePhoto = _lib.lookupFunction<CapturePhotoN, CapturePhotoD>('camera_capture_photo');

    // Session
    sessionCreate = _lib.lookupFunction<SessionCreateN, SessionCreateD>('session_create');
    sessionStartClip = _lib.lookupFunction<GetIntN, GetIntD>('session_start_clip');
    sessionStopClip = _lib.lookupFunction<StopRecN, StopRecD>('session_stop_clip');
    sessionDeleteLastClip = _lib.lookupFunction<StopRecN, StopRecD>('session_delete_last_clip');
    sessionGetClipCount = _lib.lookupFunction<GetIntN, GetIntD>('session_get_clip_count');
    sessionGetTotalDurationMs = _lib.lookupFunction<SessionGetDurN, SessionGetDurD>('session_get_total_duration_ms');
    sessionMerge = _lib.lookupFunction<SessionMergeN, SessionMergeD>('session_merge');
    sessionSetMaxDuration = _lib.lookupFunction<SessionSetMaxN, SessionSetMaxD>('session_set_max_duration');
    sessionDestroy = _lib.lookupFunction<StopRecN, StopRecD>('session_destroy');

    // Editor
    editorTrim = _lib.lookupFunction<EditorTrimN, EditorTrimD>('editor_trim');
    editorChangeSpeed = _lib.lookupFunction<EditorSpeedN, EditorSpeedD>('editor_change_speed');
    editorMuteVideo = _lib.lookupFunction<EditorMuteN, EditorMuteD>('editor_mute_video');
    editorGetDurationMs = _lib.lookupFunction<EditorGetDurN, EditorGetDurD>('editor_get_duration_ms');
    editorGetWidth = _lib.lookupFunction<EditorGetDimN, EditorGetDimD>('editor_get_width');
    editorGetHeight = _lib.lookupFunction<EditorGetDimN, EditorGetDimD>('editor_get_height');

    // Audio
    audioStartRecording = _lib.lookupFunction<AudioStartN, AudioStartD>('audio_start_recording');
    audioStopRecording = _lib.lookupFunction<StopRecN, StopRecD>('audio_stop_recording');
    audioIsRecording = _lib.lookupFunction<GetIntN, GetIntD>('audio_is_recording');

    // Storage
    storageSetThreshold = _lib.lookupFunction<StorageSetThresholdN, StorageSetThresholdD>('storage_set_threshold_mb');
    storageIsLow = _lib.lookupFunction<StorageIsLowN, StorageIsLowD>('storage_is_low');

  }

  static CleanCamFFI get instance {
    _instance ??= CleanCamFFI._();
    return _instance!;
  }
}
