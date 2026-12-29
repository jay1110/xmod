#ifndef XMOD_WEAPON_RELOAD_H
#define XMOD_WEAPON_RELOAD_H

// Use the animation chosen at reload start, even if the player levels up
// mid-reload or the viewer is following a player with different skills.
inline int BG_ReloadTimeForAnim( int weapon, int anim ) {
	const int duration = GetAmmoTableData( weapon )->reloadTime;
	if ( anim == WEAP_RELOAD2 && BG_isLightWeaponSupportingFastReload( weapon ) ) {
		// 0.65f can truncate an exact 975 ms to 974 ms.
		return static_cast<int>( duration * 65LL / 100 );
	}
	return duration;
}

// The off-hand uses a single pistol's clip slot, but the equipped pair's
// magazine size. Custom scripts can give the two weapons different capacities.
inline bool BG_MagazinesFull( const playerState_t &ps, int weapon ) {
	const int capacity = GetAmmoTableData( weapon )->maxclip;
	if ( ps.ammoclip[BG_FindClipForWeapon( (weapon_t)weapon )] < capacity ) {
		return false;
	}
	return !BG_IsAkimboWeapon( weapon ) ||
		ps.ammoclip[BG_FindClipForWeapon( (weapon_t)BG_AkimboSidearm( weapon ) )] >= capacity;
}

// Semi-auto fire can shorten the gap between shots, never a magazine change.
inline bool BG_CanShortenShotDelay( const playerState_t &ps ) {
	return ps.weaponstate != WEAPON_RELOADING &&
		ps.weaponTime <= (BG_IsAkimboWeapon( ps.weapon ) ? 50 : 150);
}

#endif
