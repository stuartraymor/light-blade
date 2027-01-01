#ifndef GameVersion
; Written by make-manifest.ps1. Do not edit by hand.
#define GameVersion "0.2.0"
#define BaseUrl "https://github.com/stuartraymor/light-blade/releases/download/v0.2.0/"
#define UnpackedBytes "4601084613"
#else
procedure FillParts;
begin
  AddPart('LightBlade-win64.7z.001', '524288000', 'f4bd33b3972ced2ca5f400fd707e32ae6dcf67ef1dc14ed03dc7921721aede48');
  AddPart('LightBlade-win64.7z.002', '524288000', '8a943e3fd813f4d401609ff245b5b603ede82a23a1fde1c173b857e9c4fac11a');
  AddPart('LightBlade-win64.7z.003', '524288000', '8b7eb23605743e09dd697da5c84a8e23ea171b8d06808b15ff11f34a6cce817a');
  AddPart('LightBlade-win64.7z.004', '524288000', '5ecaa31ce9463845381905d3ad13fd75d8ed76213fed5652ac9d5f6a808e1e8b');
  AddPart('LightBlade-win64.7z.005', '524288000', 'b2b794168c8f9956c60c1947523ed621cfdefe127a9fcfdb03a969854ee808fe');
  AddPart('LightBlade-win64.7z.006', '524288000', '86679fe547e2618ecdb7c8d489f5a85b9b5a9b71db074380596487fb68bfb170');
  AddPart('LightBlade-win64.7z.007', '524288000', 'e630181309a24cc17f1e3f25e7bc1ed62819e238148a4bfd88b4fef8168c2888');
  AddPart('LightBlade-win64.7z.008', '391791688', '6ce11c337d442a9de5c8720ff68024c47f688561b5caebca462e90b2732c2f58');
end;
#endif
