// Fixture of HiderHost_SlotWriters_Fixture: one of the three files that may name the slots (the real file is src/ri/hiders/hiderHost.h).
namespace detail {
    extern int *hiderHostSlot;
    extern int *hiderFilmSlot;
} // namespace detail
void installHiderHostForTest(int *host, int *film);
