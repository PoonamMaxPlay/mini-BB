import 'dart:ffi';
import 'dart:io';
import 'package:flutter/material.dart';
import 'package:ffi/ffi.dart';
import 'package:path_provider/path_provider.dart';
import 'package:flutter/foundation.dart';
import 'package:flutter/gestures.dart';
import 'package:flutter/rendering.dart';
import 'package:flutter/services.dart';
import 'package:permission_handler/permission_handler.dart';
import 'services/cleancam_ffi.dart';


// Define the function signature for the logic test
typedef TestLogicNative = Int32 Function(Pointer<Utf8> cacheDir);
typedef TestLogicDart = int Function(Pointer<Utf8> cacheDir);

typedef CameraStartRecordingNative = Int32 Function(Pointer<Utf8> path);
typedef CameraStartRecordingDart = int Function(Pointer<Utf8> path);

typedef CameraStopRecordingNative = Void Function();
typedef CameraStopRecordingDart = void Function();

typedef CameraFlipNative = Void Function();
typedef CameraFlipDart = void Function();

void main() {
  runApp(const MyApp());
}

class MyApp extends StatelessWidget {
  const MyApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      theme: ThemeData(useMaterial3: true, colorSchemeSeed: Colors.blue),
      home: const CleanCamTestPage(),
    );
  }
}

class CleanCamTestPage extends StatefulWidget {
  const CleanCamTestPage({super.key});

  @override
  State<CleanCamTestPage> createState() => _CleanCamTestPageState();
}

class _CleanCamTestPageState extends State<CleanCamTestPage> {
  String _status = "Ready to test";
  bool _isRunning = false;
  bool _showCamera = false; // added to control preview visibility
  bool _is4K = false;
  bool _isRecording = false;
  bool _isFrontCamera = false;

  
  late final DynamicLibrary _nativeLib;
  late final CameraStartRecordingDart _startRecording;
  late final CameraStopRecordingDart _stopRecording;
  late final CameraFlipDart _flipCamera;


  @override
  void initState() {
    super.initState();
    _nativeLib = Platform.isAndroid ? DynamicLibrary.open("libcleancam.so") : DynamicLibrary.process();
    _startRecording = _nativeLib.lookup<NativeFunction<CameraStartRecordingNative>>("camera_start_recording").asFunction();
    _stopRecording = _nativeLib.lookup<NativeFunction<CameraStopRecordingNative>>("camera_stop_recording").asFunction();
    _flipCamera = _nativeLib.lookup<NativeFunction<CameraFlipNative>>("camera_flip").asFunction();
    
    // Initialize FFI and storage
    CleanCamFFI.instance.setStorageThreshold(200);
  }


  Future<void> _toggleRecording() async {
    if (!_isRecording) {
      final directory = await getTemporaryDirectory();
      final path = "${directory.path}/recording_${DateTime.now().millisecondsSinceEpoch}.mp4";
      final pathPtr = path.toNativeUtf8();
      
      // Check storage
      if (CleanCamFFI.instance.isStorageLow(path)) {
        setState(() => _status = "Low storage, cannot record");
        return;
      }

      final result = _startRecording(pathPtr);

      if (result == 1) {
        setState(() {
          _isRecording = true;
          _status = "Recording to $path";
        });
      } else {
        setState(() => _status = "Failed to start recording");
      }
    } else {
      _stopRecording();
      setState(() {
        _isRecording = false;
        _status = "Recording saved";
      });
    }
  }

  Future<void> _runLogicTest() async {
    setState(() {
      _isRunning = true;
      _status = "Running C++ Logic Test...";
    });

    try {
      final DynamicLibrary nativeLib = Platform.isAndroid
          ? DynamicLibrary.open("libcleancam.so")
          : DynamicLibrary.process();

      final TestLogicDart testLogic = nativeLib
          .lookup<NativeFunction<TestLogicNative>>("test_cleancam_logic")
          .asFunction();

      final directory = await getTemporaryDirectory();
      final cachePath = directory.path.toNativeUtf8();

      int result = testLogic(cachePath);

      setState(() {
        _status = result == 1 
            ? "SUCCESS: Logic test passed!" 
            : "FAILED: Logic test returned 0";
      });
    } catch (e) {
      setState(() { _status = "ERROR: $e"; });
    } finally {
      setState(() { _isRunning = false; });
    }
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(title: const Text("CleanCam Pro")),
      body: Stack(
        children: [
          // 1. The Camera Preview (Native Layer)
          if (_showCamera)
            SizedBox.expand(
              child: FittedBox(
                fit: BoxFit.cover,
                child: SizedBox(
                  width: 1080,
                  height: 1920,
                  child: RotatedBox(
                    quarterTurns: 1,
                    child: PlatformViewLink(
                      viewType: 'cleancam_view',
                      surfaceFactory: (context, controller) {
                        return AndroidViewSurface(
                          controller: controller as AndroidViewController,
                          gestureRecognizers: const <Factory<OneSequenceGestureRecognizer>>{},
                          hitTestBehavior: PlatformViewHitTestBehavior.opaque,
                        );
                      },
                      onCreatePlatformView: (params) {
                        return PlatformViewsService.initSurfaceAndroidView(
                          id: params.id,
                          viewType: 'cleancam_view',
                          layoutDirection: TextDirection.ltr,
                          creationParams: const {},
                          creationParamsCodec: const StandardMessageCodec(),
                          onFocus: () {
                            params.onFocusChanged(true);
                          },
                        )
                          ..addOnPlatformViewCreatedListener(params.onPlatformViewCreated)
                          ..create();
                      },
                    ),
                  ),
                ),
              ),
            )
          else
            Container(
              color: Colors.black87,
              child: const Center(
                child: Text(
                  "Camera is OFF",
                  style: TextStyle(color: Colors.white, fontSize: 18),
                ),
              ),
            ),

          // 2. The Bottom Sheet UI (Flutter Layer)
          Align(
            alignment: Alignment.bottomCenter,
            child: Container(
              height: 200,
              decoration: const BoxDecoration(
                color: Colors.white,
                borderRadius: BorderRadius.only(
                  topLeft: Radius.circular(30),
                  topRight: Radius.circular(30),
                ),
                boxShadow: [BoxShadow(color: Colors.black26, blurRadius: 10)],
              ),
              child: Column(
                children: [
                  const SizedBox(height: 10),
                  Container(width: 40, height: 5, color: Colors.grey[300]),
                  const Padding(
                    padding: EdgeInsets.all(15.0),
                    child: Text("CleanCam Control Panel", style: TextStyle(fontWeight: FontWeight.bold)),
                  ),
                  Row(
                    mainAxisAlignment: MainAxisAlignment.spaceEvenly,
                    children: [
                      _buildControl(
                        icon: _showCamera ? Icons.videocam_off : Icons.videocam,
                        label: _showCamera ? "Stop Cam" : "Start Cam",
                        onTap: () async {
                          if (!_showCamera) {
                            final status = await Permission.camera.request();
                            if (status.isGranted) {
                              setState(() => _showCamera = true);
                            } else {
                              setState(() => _status = "Permission Denied");
                            }
                          } else {
                            setState(() => _showCamera = false);
                          }
                        },
                        color: _showCamera ? Colors.red : Colors.green,
                      ),
                      _buildControl(
                        icon: Icons.science,
                        label: "Logic Test",
                        onTap: _isRunning ? null : _runLogicTest,
                        color: Colors.blue,
                      ),
                      _buildControl(
                        icon: _isRecording ? Icons.stop : Icons.fiber_manual_record,
                        label: _isRecording ? "Stop Rec" : "Record",
                        onTap: !_showCamera ? null : _toggleRecording,
                        color: _isRecording ? Colors.red : Colors.grey[800]!,
                      ),
                        // Resolution toggle
                        _buildControl(
                          icon: Icons.high_quality,
                          label: _is4K ? "4K ON" : "4K OFF",
                          onTap: !_showCamera ? null : () async {
                            // Toggle resolution
                            setState(() => _is4K = !_is4K);
                            final int w = _is4K ? 3840 : 1080;
                            final int h = _is4K ? 2160 : 1920;
                            CleanCamFFI.instance.setResolution(w, h);
                          },
                          color: _is4K ? Colors.purple : Colors.grey[600]!,
                        ),
                      _buildControl(
                        icon: Icons.flip_camera_android,
                        label: _isFrontCamera ? "Back Cam" : "Front Cam",
                        onTap: !_showCamera ? null : () {
                          _flipCamera();
                          setState(() => _isFrontCamera = !_isFrontCamera);
                        },
                        color: Colors.orange,
                      ),
                    ],
                  ),
                  const Spacer(),
                  if (_isRecording)
                    const Padding(
                      padding: EdgeInsets.only(bottom: 5),
                      child: Row(
                        mainAxisAlignment: MainAxisAlignment.center,
                        children: [
                           Icon(Icons.circle, color: Colors.red, size: 10),
                           SizedBox(width: 5),
                           Text("REC", style: TextStyle(color: Colors.red, fontWeight: FontWeight.bold, fontSize: 10)),
                        ],
                      ),
                    ),
                  Padding(
                    padding: const EdgeInsets.only(bottom: 20),
                    child: Text(_status, style: const TextStyle(fontSize: 12, color: Colors.grey)),
                  ),
                ],
              ),
            ),
          ),
        ],
      ),
    );
  }

  Widget _buildControl({required IconData icon, required String label, VoidCallback? onTap, required Color color}) {
    return Column(
      children: [
        IconButton.filled(
          onPressed: onTap,
          icon: Icon(icon),
          style: IconButton.styleFrom(backgroundColor: color),
        ),
        Text(label, style: const TextStyle(fontSize: 12)),
      ],
    );
  }
}
