int __stdcall MessageBoxA(void* hWnd, const char* lpText, const char* lpCaption, unsigned int uType);

int main(void) {
    MessageBoxA(0, "Hello from self-hosted C compiler!", "Win32 __stdcall", 0x40);
    return 0;
}
