// Fixture of HiderHost_SlotWriters_Fixture: a test that calls the seam (a call is not a definition) and names no slot; it must not be reported.
int main() {
    installHiderHostForTest(0, 0);
    uninstallHiderHostForTest();
    return 0;
}
