#ifndef GameVersion
; Written by make-manifest.ps1. Do not edit by hand.
#define GameVersion "0.2.0"
#define BaseUrl "https://github.com/stuartraymor/light-blade/releases/download/v0.2.0/"
#define UnpackedBytes "4554854576"
#else
procedure FillParts;
begin
  AddPart('LightBlade-win64.7z.001', '524288000', '170ab899c1cf5aad0d1f683f444e7b3a7172da33eb87931e7eada81304657c57');
  AddPart('LightBlade-win64.7z.002', '524288000', '6dab1cafed1b3312972d28bd555c912c8d6a443c240a812e8b3b3f93c0b5fdf3');
  AddPart('LightBlade-win64.7z.003', '524288000', 'f0b097b2ecc3cbad4876ceb04e5a0b4752c8c005fe7e837a8905766463d84bfe');
  AddPart('LightBlade-win64.7z.004', '524288000', '4ae398f46927aee58744df8e2a5f4a0a9327f980f37746558fec687dc8d69e8c');
  AddPart('LightBlade-win64.7z.005', '524288000', '2d38516edc782c426cb68898658ed254a60917c581d67e3610d8460e03fb27bb');
  AddPart('LightBlade-win64.7z.006', '524288000', '6821cac00627821c7fe96a3e6945814703f36ccb53d5f95301adb1cb17dc6a96');
  AddPart('LightBlade-win64.7z.007', '524288000', 'ccb79fd0751d4d2e0a92bf7657acb43410262bd7705cf5df69e20db537e818ab');
  AddPart('LightBlade-win64.7z.008', '383669668', 'e100f60a6e9fff9c769e37d0b573573cd0a5214d89e3816db5dcc764b63d7b9b');
end;
#endif
