#ifndef MIGRATION_H
#define MIGRATION_H

/**
 * Moves settings, sound profiles and audio configs from HeadsetKontrol,
 * which Headroom used to be called, the first time Headroom starts.
 * Does nothing once Headroom has its own settings.
 */
void migrateFromHeadsetKontrol();

#endif // MIGRATION_H
