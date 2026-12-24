// Records the sound of one program and of nothing else: record.exe <process id> <out.wav> <seconds>
// cl /nologo /std:c++20 /EHsc /O2 record.cpp ole32.lib mmdevapi.lib    (Windows 10 2004 or later)
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audioclientactivationparams.h>
#include <wrl/implements.h>
#include <cstdio>
#include <vector>
using namespace Microsoft::WRL;

struct Ready : RuntimeClass<RuntimeClassFlags<ClassicCom>, FtmBase, IActivateAudioInterfaceCompletionHandler> {
	HANDLE done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
	IFACEMETHODIMP ActivateCompleted(IActivateAudioInterfaceAsyncOperation*) override { SetEvent(done); return S_OK; }
};

int wmain(int, wchar_t** a) {
	CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	AUDIOCLIENT_ACTIVATION_PARAMS p = {};
	p.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
	p.ProcessLoopbackParams.TargetProcessId = _wtoi(a[1]);
	p.ProcessLoopbackParams.ProcessLoopbackMode = PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;
	PROPVARIANT v = {};
	v.vt = VT_BLOB, v.blob.cbSize = sizeof p, v.blob.pBlobData = (BYTE*)&p;
	auto ready = Make<Ready>();
	ComPtr<IActivateAudioInterfaceAsyncOperation> op;
	HRESULT hr = ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof(IAudioClient), &v, ready.Get(), &op), got = E_FAIL;
	if (SUCCEEDED(hr)) WaitForSingleObject(ready->done, 5000);
	ComPtr<IUnknown> u;
	ComPtr<IAudioClient> client;
	ComPtr<IAudioCaptureClient> capture;
	if (SUCCEEDED(hr)) hr = op->GetActivateResult(&got, &u);
	if (SUCCEEDED(hr)) hr = got;
	if (SUCCEEDED(hr)) hr = u.As(&client);
	WAVEFORMATEX f = {WAVE_FORMAT_PCM, 1, 44100, 88200, 2, 16, 0};
	if (SUCCEEDED(hr)) hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM, 2000000, 0, &f, nullptr);
	if (SUCCEEDED(hr)) hr = client->GetService(IID_PPV_ARGS(&capture));
	if (SUCCEEDED(hr)) hr = client->Start();
	if (FAILED(hr)) { printf("failed 0x%08lx\n", hr); return 1; }
	std::vector<short> sound; // placed by the clock, because nothing comes while the program is quiet
	LARGE_INTEGER hz, t0, t;
	QueryPerformanceFrequency(&hz);
	QueryPerformanceCounter(&t0);
	FILETIME now;
	GetSystemTimePreciseAsFileTime(&now);
	printf("%.4f\n", ((((unsigned long long)now.dwHighDateTime << 32) | now.dwLowDateTime) - 116444736000000000ull) / 1e7);
	fflush(stdout);
	double most = _wtof(a[3]);
	for (;;) {
		QueryPerformanceCounter(&t);
		if (double(t.QuadPart - t0.QuadPart) / hz.QuadPart > most) break;
		UINT32 n = 0;
		while (SUCCEEDED(capture->GetNextPacketSize(&n)) && n) {
			BYTE* d;
			DWORD flags;
			UINT64 at;
			if (FAILED(capture->GetBuffer(&d, &n, &flags, nullptr, &at))) break;
			double s = double((long long)at - t0.QuadPart * 10000000 / hz.QuadPart) / 1e7;
			size_t from = s > 0 ? size_t(s * 44100) : 0;
			if (from < sound.size() && sound.size() - from < 4410) from = sound.size(); // a small overlap is a rounding error
			if (sound.size() < from + n) sound.resize(from + n);
			if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT)) memcpy(&sound[from], d, n * 2);
			capture->ReleaseBuffer(n);
		}
		Sleep(5);
	}
	FILE* o;
	_wfopen_s(&o, a[2], L"wb");
	DWORD bytes = DWORD(sound.size() * 2), riff = 36 + bytes, sixteen = 16;
	fwrite("RIFF", 1, 4, o), fwrite(&riff, 4, 1, o), fwrite("WAVEfmt ", 1, 8, o), fwrite(&sixteen, 4, 1, o), fwrite(&f, 16, 1, o);
	fwrite("data", 1, 4, o), fwrite(&bytes, 4, 1, o), fwrite(sound.data(), 2, sound.size(), o);
	fclose(o);
}
