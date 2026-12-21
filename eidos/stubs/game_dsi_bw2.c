/*
 * stubs/game_dsi_bw2.c -- what the port keeps of pokebw2's
 * src/system/game/game_dsi.c, Black 2's copy of Black's app_env.c.
 *
 * stubs/game_app_env.c says why the boot leaves the unit out whole: the port
 * has no wireless unless a Link session is open, and the game must be told
 * so before it starts a wireless session.  The five functions are the same
 * as Black's, one for one, under the names pokebw2's game_dsi.c gives them
 * (paired by reading both units; tools/bw2_names.tsv holds the first pair):
 *
 *   APP_ENV_IsRunOnTwl                  isRunningOnDSi
 *   APP_ENV_HasParentalControlBits      canPlayerExchangePhotos
 *   APP_ENV_IsWirelessAvailable         isWirelessEnabled
 *   APP_ENV_IsEulaAgreed                hasLicenseBeenAccepted
 *   APP_ENV_GetOwnerColorAndBirthMonth  getBirthdayMonthDay
 *
 * Black 2 asks the SDK (OS_IsAvailableWireless) where Black read the
 * parental bits; the port answers the same thing in both: the Link
 * session's state.
 */

typedef unsigned char u8;
typedef int BOOL;

extern int OS_IsRunOnTwl(void);
extern const void *OS_GetParentalControlInfoPtr(void);
extern int OS_IsAgreeEULA(void);
extern void OS_GetOwnerInfo(void *info);
extern int bw_link_wireless_on(void);

BOOL isRunningOnDSi(void)
{
    return OS_IsRunOnTwl();
}

BOOL canPlayerExchangePhotos(void)
{
    if (isRunningOnDSi()) {
        /* OSParentalControlInfo: bit 0 wirelessOn, bit 5 parentalWirelessOn */
        const u8 *info = (const u8 *)OS_GetParentalControlInfoPtr();

        return (info[0] & 0x01u) && (info[0] & 0x20u) ? 1 : 0;
    }
    return 0;
}

BOOL isWirelessEnabled(void)
{
    return bw_link_wireless_on();
}

BOOL hasLicenseBeenAccepted(void)
{
    if (isRunningOnDSi() == 1) {
        return OS_IsAgreeEULA();
    }
    return 1;
}

/* OSOwnerInfo (0x54 bytes): the birthday's month and day at 2 and 3. */
void getBirthdayMonthDay(u8 *month, u8 *day)
{
    u8 info[0x54];

    OS_GetOwnerInfo(info);
    *month = info[2];
    *day = info[3];
}
