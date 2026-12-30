#include "mcc/vista.h"

/* The names of the class and its functions are ours. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/panorama/panorama.h"
#include "networking/panorama/panorama_achievements.h"
#include "networking/panorama/panorama_favorites.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/panorama/panorama_user_history.h"
#include "networking/panorama/panorama_user_profile.h"
#include "networking/panorama/xlive_interface.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"

#include <winsock2.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\panorama\\panorama.cpp"

#define SOCKET_ERROR (-1)

/* what XNetGetConnectStatus returns for a connection that stands */
#define XNET_CONNECT_STATUS_CONNECTED 2

/* the open type of XOnlineGetNatType */
#define XONLINE_NAT_OPEN 1

/* ---------- forward declarations */

struct WSAData;
struct XLIVE_INITIALIZE_INFO;
struct XNADDR;
struct XNetStartupParams;
struct fd_set;
struct s_locator_service_initialize_info;
struct s_xlive_profile_settings;
struct s_xlive_string_data;
struct s_xlive_string_verify_response;
struct s_xlocator_filter_group;
struct s_xlocator_sorter;
struct s_xsession_info;
struct s_xuser_property;
struct timeval;

/* ---------- types */

struct XNKID
{
	byte ab[8];
};

struct XNKEY
{
	byte ab[16];
};

struct XNQOSINFO
{
	byte bFlags;
	byte bReserved;
	word cProbesXmit;
	word cProbesRecv;
	word cbData;
	byte *pbData;
	word wRttMinInMsecs;
	word wRttMedInMsecs;
	dword dwUpBitsPerSec;
	dword dwDnBitsPerSec;
};

struct XNQOS
{
	unsigned int cxnqos;
	unsigned int cxnqosPending;
	XNQOSINFO axnqosinfo[1];
};

/* everything that Live stores for the user */
class c_panorama
{
public:
	c_panorama_friends friends;
	c_panorama_favorites favorites;
	c_panorama_user_history user_history;
	c_panorama_achievements achievements;
	c_panorama_user_profile user_profile;
};

/* ---------- prototypes */

extern "C"
{
	__declspec(dllimport) dword __stdcall htonl(dword hostlong);
	__declspec(dllimport) word __stdcall htons(word hostshort);
	__declspec(dllimport) dword __stdcall ntohl(dword netlong);
	__declspec(dllimport) word __stdcall ntohs(word netshort);
}

/* ---------- private variables */

static c_panorama g_panorama;

/* ---------- public code */

void panorama_initialize(void)
{
	g_panorama.friends.initialize();
	g_panorama.favorites.initialize();
	g_panorama.user_history.initialize();
	g_panorama.achievements.initialize();
	g_panorama.user_profile.initialize();
}

void panorama_dispose(void)
{
	g_panorama.user_profile.dispose();
	g_panorama.achievements.dispose();
	g_panorama.user_history.dispose();
	g_panorama.favorites.dispose();
	g_panorama.friends.dispose();
}

void panorama_update(void)
{
	g_panorama.friends.update();
	g_panorama.favorites.update();
	g_panorama.user_history.update();
	g_panorama.achievements.update();
	g_panorama.user_profile.update();
}

c_panorama_friends *panorama_friends_get(void)
{
	return &g_panorama.friends;
}

c_panorama_favorites *panorama_favorites_get(void)
{
	return &g_panorama.favorites;
}

c_panorama_user_history *panorama_user_history_get(void)
{
	return &g_panorama.user_history;
}

c_panorama_achievements *panorama_achievements_get(void)
{
	return &g_panorama.achievements;
}

c_panorama_user_profile *panorama_user_profile_get(void)
{
	return &g_panorama.user_profile;
}

/* ---------- xlive.dll */

/* MCC has no Games for Windows - LIVE: these stand in for the functions that the game imported from it.
	They stand in the DLL in the order of their names. Nobody calls some of them any more: where the functions that the Vista game imported
	fit the places between the others exactly they have those names, the others are called xlive_unused; that name is ours. */

extern "C" unsigned long __stdcall XCancelOverlapped(s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" int __stdcall XCloseHandle(void *handle)
{
	return 0;
}

extern "C" unsigned long __stdcall XCustomGetLastActionPress(unsigned long *user_index, unsigned long *action_index, t_xuid *xuid)
{
	return 0;
}

extern "C" void __stdcall XCustomSetAction(unsigned long action_index, wchar_t const *text, unsigned long flags)
{
}

extern "C" unsigned long __stdcall XEnumerate(void *enumerator, void *buffer, unsigned long buffer_size, unsigned long *items_returned, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" unsigned long __stdcall XFriendsCreateEnumerator(unsigned long user_index, unsigned long starting_index, unsigned long friends_to_return, unsigned long *buffer_size, void **enumerator)
{
	return 0;
}

extern "C" unsigned long __stdcall XGetOverlappedExtendedError(s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" unsigned long __stdcall XGetOverlappedResult(s_xlive_overlapped *overlapped, unsigned long *result, int wait)
{
	*result = 0;

	return 0;
}

extern "C" unsigned long __stdcall XInviteGetAcceptedInfo(unsigned long user_index, s_xlive_invite_info *info)
{
	return 0;
}

extern "C" long __stdcall XLiveGetUpdateInformation(s_xlive_update_information *information)
{
	return 0;
}

extern "C" long __stdcall XLiveInitialize(XLIVE_INITIALIZE_INFO *info)
{
	return 0;
}

extern "C" unsigned long __stdcall xlive_unused0(void)
{
	return 0;
}

extern "C" long __stdcall XLiveRegisterDataSection(wchar_t const *name, void *data, unsigned long data_size)
{
	return 0;
}

extern "C" unsigned long __stdcall xlive_unused1(void)
{
	return 0;
}

extern "C" unsigned long __stdcall xlive_unused2(void)
{
	return 0;
}

extern "C" unsigned long __stdcall xlive_unused3(void)
{
	return 0;
}

extern "C" unsigned long __stdcall xlive_unused4(void)
{
	return 0;
}

extern "C" void __stdcall XLiveUninitialize(void)
{
}

extern "C" long __stdcall XLiveUnregisterDataSection(wchar_t const *name)
{
	return 0;
}

extern "C" long __stdcall XLiveUpdateSystem(wchar_t const *relaunch_command_line)
{
	return 0;
}

extern "C" long __stdcall XLocatorCreateKey(XNKID *pxnkid, XNKEY *pxnkey)
{
	return 0;
}

extern "C" unsigned long __stdcall XLocatorCreateServerEnumerator(unsigned long user_index, unsigned long item_count, unsigned long required_property_id_count, unsigned long const *required_property_ids, unsigned long filter_group_count, s_xlocator_filter_group const *filter_groups, unsigned long sorter_count, s_xlocator_sorter const *sorters, unsigned long *buffer_size, void **enumerator)
{
	return 0;
}

extern "C" long __stdcall XLocatorGetServiceProperty(unsigned long user_index, unsigned long property_count, s_xuser_property *properties, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" long __stdcall XLocatorServerAdvertise(unsigned long user_index, unsigned long server_type, s_transport_secure_identifier session_id, s_transport_secure_key session_key, unsigned long maximum_public_slots, unsigned long maximum_private_slots, unsigned long filled_public_slots, unsigned long filled_private_slots, unsigned long property_count, s_xuser_property *properties, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" long __stdcall XLocatorServerUnAdvertise(unsigned long user_index, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" long __stdcall XLocatorServiceInitialize(s_locator_service_initialize_info const *info, void **service_handle)
{
	return 0;
}

extern "C" long __stdcall XLocatorServiceUnInitialize(void *service_handle)
{
	return 0;
}

extern "C" int __stdcall XNetCleanup(void)
{
	return 0;
}

extern "C" int __stdcall XNetConnect(in_addr const ina)
{
	return 0;
}

extern "C" int __stdcall XNetCreateKey(XNKID *pxnkid, XNKEY *pxnkey)
{
	transport_secure_random(sizeof(pxnkid->ab), pxnkid->ab);
	transport_secure_random(sizeof(pxnkey->ab), pxnkey->ab);

	return 0;
}

extern "C" dword __stdcall XNetGetConnectStatus(in_addr const ina)
{
	return XNET_CONNECT_STATUS_CONNECTED;
}

extern "C" dword __stdcall XNetGetEthernetLinkStatus(void)
{
	return 0;
}

extern "C" dword __stdcall XNetGetTitleXnAddr(XNADDR *pxna)
{
	return 0;
}

extern "C" int __stdcall XNetInAddrToXnAddr(in_addr const ina, XNADDR *pxna, XNKID *pxnkid)
{
	return 1;
}

extern "C" int __stdcall XNetQosListen(XNKID const *pxnkid, byte const *pb, unsigned int cb, dword dwBitsPerSec, dword dwFlags)
{
	return 0;
}

extern "C" int __stdcall XNetQosLookup(unsigned int cxna, XNADDR const *apxna[], XNKID const *apxnkid[], XNKEY const *apxnkey[], unsigned int cina, in_addr const aina[], dword const adwServiceId[], unsigned int cProbes, dword dwBitsPerSec, dword dwFlags, void *hEvent, XNQOS **ppxnqos)
{
	static XNQOS qos;

	*ppxnqos = &qos;
	qos.cxnqos = 1;
	(*ppxnqos)->cxnqosPending = 0;

	return 0;
}

extern "C" int __stdcall XNetQosRelease(XNQOS *pxnqos)
{
	return 0;
}

extern "C" int __stdcall XNetQosServiceLookup(dword dwFlags, void *hEvent, XNQOS **ppxnqos)
{
	return 0;
}

extern "C" int __stdcall XNetRandom(byte *pb, unsigned int cb)
{
	return 1;
}

extern "C" int __stdcall XNetRegisterKey(XNKID const *pxnkid, XNKEY const *pxnkey)
{
	return 0;
}

extern "C" dword __stdcall XNetSetSystemLinkPort(word port)
{
	return 0;
}

extern "C" int __stdcall XNetStartup(XNetStartupParams const *params)
{
	return 0;
}

extern "C" int __stdcall XNetUnregisterInAddr(in_addr const ina)
{
	return 0;
}

extern "C" int __stdcall XNetUnregisterKey(XNKID const *pxnkid)
{
	return 0;
}

extern "C" int __stdcall XNetXnAddrToInAddr(XNADDR const *pxna, XNKID const *pxnkid, in_addr *pina)
{
	return 1;
}

extern "C" void *__stdcall XNotifyCreateListener(unsigned __int64 areas)
{
	return NULL;
}

extern "C" unsigned long __stdcall XNotifyDelayUI(unsigned long milliseconds)
{
	return 0;
}

extern "C" int __stdcall XNotifyGetNext(void *listener, unsigned long notification_filter, unsigned long *notification, size_t *param)
{
	return 0;
}

extern "C" unsigned long __stdcall xlive_unused5(void)
{
	return 0;
}

extern "C" unsigned long __stdcall XOnlineGetNatType(void)
{
	return XONLINE_NAT_OPEN;
}

extern "C" dword __stdcall XOnlineStartup(void)
{
	return 0;
}

extern "C" unsigned long __stdcall XSessionCreate(unsigned long flags, unsigned long user_index, unsigned long maximum_public_slots, unsigned long maximum_private_slots, unsigned __int64 *session_nonce, s_xsession_info *session_info, s_xlive_overlapped *overlapped, void **session_handle)
{
	return 0;
}

extern "C" unsigned long __stdcall XSessionDelete(void *session_handle, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" unsigned long __stdcall XSessionJoinLocal(void *session_handle, unsigned long user_count, unsigned long const *user_indices, int const *private_slots, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" unsigned long __stdcall XSessionJoinRemote(void *session_handle, unsigned long xuid_count, t_xuid const *xuids, int const *private_slots, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" unsigned long __stdcall XSessionLeaveLocal(void *session_handle, unsigned long user_count, unsigned long const *user_indices, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" unsigned long __stdcall XSessionLeaveRemote(void *session_handle, unsigned long xuid_count, t_xuid const *xuids, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" unsigned long __stdcall xlive_unused6(void)
{
	return 0;
}

extern "C" unsigned long __stdcall XShowGamerCardUI(unsigned long user_index, t_xuid xuid)
{
	return 0;
}

extern "C" unsigned long __stdcall XShowGuideUI(unsigned long user_index)
{
	return 0;
}

extern "C" unsigned long __stdcall XShowSigninUI(unsigned long pane_count, unsigned long flags)
{
	return 0;
}

extern "C" SOCKET __stdcall XSocketAccept(SOCKET s, sockaddr *addr, int *addrlen)
{
	return 0;
}

extern "C" int __stdcall XSocketBind(SOCKET s, sockaddr const *name, int namelen)
{
	return 0;
}

extern "C" int __stdcall XSocketClose(SOCKET s)
{
	return 0;
}

extern "C" int __stdcall XSocketConnect(SOCKET s, sockaddr const *name, int namelen)
{
	return 0;
}

extern "C" SOCKET __stdcall XSocketCreate(int af, int type, int protocol)
{
	return 0;
}

extern "C" int __stdcall XSocketGetPeerName(SOCKET s, sockaddr *name, int *namelen)
{
	return 0;
}

extern "C" int __stdcall XSocketGetSockName(SOCKET s, sockaddr *name, int *namelen)
{
	return 0;
}

extern "C" int __stdcall XSocketGetSockOpt(SOCKET s, int level, int optname, char *optval, int *optlen)
{
	return 0;
}

extern "C" dword __stdcall XSocketHTONL(dword hostlong)
{
	return htonl(hostlong);
}

extern "C" word __stdcall XSocketHTONS(word hostshort)
{
	return htons(hostshort);
}

extern "C" int __stdcall XSocketIOCTLSocket(SOCKET s, long cmd, unsigned long *argp)
{
	return 0;
}

extern "C" int __stdcall XSocketListen(SOCKET s, int backlog)
{
	return 0;
}

extern "C" dword __stdcall XSocketNTOHL(dword netlong)
{
	return ntohl(netlong);
}

extern "C" word __stdcall XSocketNTOHS(word netshort)
{
	return ntohs(netshort);
}

extern "C" int __stdcall XSocketRecv(SOCKET s, char *buf, int len, int flags)
{
	return SOCKET_ERROR;
}

extern "C" int __stdcall XSocketRecvFrom(SOCKET s, char *buf, int len, int flags, sockaddr *from, int *fromlen)
{
	return SOCKET_ERROR;
}

extern "C" int __stdcall XSocketSelect(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, timeval const *timeout)
{
	return SOCKET_ERROR;
}

extern "C" int __stdcall XSocketSend(SOCKET s, char const *buf, int len, int flags)
{
	return SOCKET_ERROR;
}

extern "C" int __stdcall XSocketSendTo(SOCKET s, char const *buf, int len, int flags, sockaddr const *to, int tolen)
{
	match_assert(THIS_FILE, 878, 0);

	return SOCKET_ERROR;
}

extern "C" int __stdcall XSocketSetSockOpt(SOCKET s, int level, int optname, char const *optval, int optlen)
{
	return 0;
}

extern "C" int __stdcall XSocketShutdown(SOCKET s, int how)
{
	return 0;
}

extern "C" unsigned long __stdcall XStorageBuildServerPath(unsigned long user_index, e_xlive_storage_facility facility, void const *facility_info, unsigned long facility_info_size, wchar_t const *item_name, wchar_t *server_path, unsigned long *server_path_length)
{
	return 0;
}

extern "C" unsigned long __stdcall XStorageDelete(unsigned long user_index, wchar_t const *server_path, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" unsigned long __stdcall XStorageDownloadToMemory(unsigned long user_index, wchar_t const *server_path, unsigned long buffer_size, void *buffer, unsigned long results_size, s_xlive_storage_download_results *results, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" unsigned long __stdcall XStorageUploadFromMemory(unsigned long user_index, wchar_t const *server_path, unsigned long buffer_size, void const *buffer, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" unsigned long __stdcall XStringVerify(unsigned long flags, char const *locale, unsigned long string_count, s_xlive_string_data const *strings, unsigned long response_size, s_xlive_string_verify_response *response, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" unsigned long __stdcall XUserCheckPrivilege(unsigned long user_index, unsigned long privilege, int *result)
{
	return 0;
}

extern "C" unsigned long __stdcall XUserCreateAchievementEnumerator(unsigned long title_id, unsigned long user_index, t_xuid xuid, unsigned long detail_flags, unsigned long starting_index, unsigned long achievement_count, unsigned long *buffer_size, void **enumerator)
{
	return 0;
}

extern "C" unsigned long __stdcall XUserGetName(unsigned long user_index, char *name, unsigned long name_size)
{
	return 0;
}

extern "C" e_xlive_signin_state __stdcall XUserGetSigninState(unsigned long user_index)
{
	return _xlive_signin_state_not_signed_in;
}

extern "C" unsigned long __stdcall XUserGetXUID(unsigned long user_index, t_xuid *xuid)
{
	transport_secure_random(sizeof(*xuid), (byte *)xuid);

	return 0;
}

extern "C" unsigned long __stdcall XUserMuteListQuery(unsigned long user_index, t_xuid xuid, int *muted)
{
	return 0;
}

extern "C" unsigned long __stdcall XUserReadProfileSettings(unsigned long title_id, unsigned long user_index, unsigned long setting_count, unsigned long const *setting_ids, unsigned long *results_size, s_xlive_profile_settings *results, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" void __stdcall XUserSetContext(unsigned long user_index, unsigned long context_id, unsigned long context_value)
{
}

extern "C" void __stdcall XUserSetProperty(unsigned long user_index, unsigned long property_id, unsigned long value_size, void const *value)
{
}

extern "C" unsigned long __stdcall XUserWriteAchievements(unsigned long achievement_count, s_xlive_user_achievement const *achievements, s_xlive_overlapped *overlapped)
{
	return 0;
}

extern "C" int __stdcall XWSACleanup(void)
{
	return 0;
}

extern "C" int __stdcall XWSAGetLastError(void)
{
	return 0;
}

extern "C" int __stdcall XWSAStartup(word wVersionRequested, WSAData *lpWSAData)
{
	return 0;
}
