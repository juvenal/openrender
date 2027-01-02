// Fixture of HiderHost_SlotWriters_Fixture: the file that may name the slots and define the two test-seam functions.
namespace detail {
    int *hiderHostSlot = 0;
    int *hiderFilmSlot = 0;
} // namespace detail
void installHiderHostForTest(int *host, int *film) {
    detail::hiderHostSlot = host;
    detail::hiderFilmSlot = film;
}
void uninstallHiderHostForTest() {
    detail::hiderHostSlot = 0;
}
