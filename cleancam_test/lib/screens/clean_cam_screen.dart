import 'dart:io';
import 'package:flutter/material.dart';
import '../services/cleancam_ffi.dart';



class CleanCamScreen extends StatefulWidget {
  const CleanCamScreen({super.key});


  @override
  State<CleanCamScreen> createState() => _CleanCamScreenState();
}

class _CleanCamScreenState extends State<CleanCamScreen> {
  // UI state
  bool _isRecording = false;
  bool _isFront = false;
  double _zoom = 1.0;


  @override
  void initState() {
    super.initState();
    // Initialize native camera
    CleanCamFFI.instance.cameraOpen();
    _isFront = CleanCamFFI.instance.isFrontCamera() == 1;
  }


  @override
  void dispose() {
    CleanCamFFI.instance.cameraStop();
    super.dispose();
  }

  void _toggleCamera() {
    CleanCamFFI.instance.cameraFlip();
    setState(() => _isFront = !_isFront);
  }

  void _setFlash(int mode) {
    CleanCamFFI.instance.setFlash(mode);
  }


  void _setZoom(double value) {
    CleanCamFFI.instance.setZoom(value);
    setState(() => _zoom = value);
  }

  void _capturePhoto() async {
    final path = "${await _tempDir}/photo_${DateTime.now().millisecondsSinceEpoch}.jpg";
    CleanCamFFI.instance.capturePhotoPath(path);
    if (!mounted) return;
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(content: Text('Photo saved: $path')),
    );
  }


  Future<String> get _tempDir async {
    final Directory dir = await Directory.systemTemp.createTemp('cleancam');
    return dir.path;
  }

  void _startStopRecording() async {
    if (_isRecording) {
      CleanCamFFI.instance.stopRecording();
      setState(() => _isRecording = false);
    } else {
      final path = "${await _tempDir}/video_${DateTime.now().millisecondsSinceEpoch}.mp4";
      CleanCamFFI.instance.startRecordingPath(path);
      setState(() => _isRecording = true);
    }

  }

  @override
  Widget build(BuildContext context) {
    final gradient = LinearGradient(
      colors: [Colors.black87, Colors.black54],
      begin: Alignment.topCenter,
      end: Alignment.bottomCenter,
    );

    return Scaffold(
      backgroundColor: Colors.black,
      body: SafeArea(
        child: Column(
          children: [
            // Camera preview (PlatformView)
            Expanded(
              child: Container(
                decoration: BoxDecoration(gradient: gradient),
                child: const AndroidView(
                  viewType: 'CleanCamView',
                  layoutDirection: TextDirection.ltr,
                ),
              ),
            ),
            // Controls
            Container(
              padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 8),
              decoration: BoxDecoration(
                color: Colors.black.withValues(alpha: 0.6),
                borderRadius: const BorderRadius.vertical(top: Radius.circular(20)),

              ),
              child: Column(
                children: [
                  // Top row: Switch, Flash, Zoom slider
                  Row(
                    mainAxisAlignment: MainAxisAlignment.spaceBetween,
                    children: [
                      IconButton(
                        icon: Icon(_isFront ? Icons.camera_front : Icons.camera_rear, color: Colors.white),
                        onPressed: _toggleCamera,
                      ),
                      PopupMenuButton<int>(
                        icon: Icon(Icons.flash_on, color: Colors.amber),
                        onSelected: _setFlash,
                        itemBuilder: (ctx) => const [
                          PopupMenuItem(value: 0, child: Text('Flash Off')),
                          PopupMenuItem(value: 1, child: Text('Flash On')),
                          PopupMenuItem(value: 2, child: Text('Torch')),
                          PopupMenuItem(value: 3, child: Text('Auto')),
                        ],
                      ),
                      Expanded(
                        child: Slider(
                          value: _zoom,
                          min: 1.0,
                          max: 5.0,
                          divisions: 40,
                          activeColor: Colors.deepPurpleAccent,
                          thumbColor: Colors.white,
                          label: '${_zoom.toStringAsFixed(1)}x',
                          onChanged: (v) => _setZoom(v),
                        ),
                      ),
                    ],
                  ),
                  const SizedBox(height: 8),
                  // Bottom row: Capture / Record
                  Row(
                    mainAxisAlignment: MainAxisAlignment.spaceEvenly,
                    children: [
                      // Capture Photo
                      GestureDetector(
                        onTap: _capturePhoto,
                        child: Container(
                          width: 60,
                          height: 60,
                          decoration: BoxDecoration(
                            shape: BoxShape.circle,
                            border: Border.all(color: Colors.white, width: 2),
                          ),
                        ),
                      ),
                      // Record button
                      GestureDetector(
                        onTap: _startStopRecording,
                        child: Container(
                          width: 70,
                          height: 70,
                          decoration: BoxDecoration(
                            shape: BoxShape.circle,
                            color: _isRecording ? Colors.redAccent : Colors.white,
                          ),
                        ),
                      ),
                      // Placeholder for future edit button
                      IconButton(
                        icon: const Icon(Icons.edit, color: Colors.white),
                        onPressed: () {
                          // TODO: open editing UI
                        },
                      ),
                    ],
                  ),
                ],
              ),
            ),
          ],
        ),
      ),
    );
  }
}
