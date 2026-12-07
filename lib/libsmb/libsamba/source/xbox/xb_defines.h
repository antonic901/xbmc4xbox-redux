#ifndef XBOX_SMB__DEFINES_H
#define XBOX_SMB__DEFINES_H

#define SHLIBEXT "so"											// not used on xbox
#define LIBDIR "T:"												// not used on xbox
#define CONFIGFILE "Q:\\smb.conf"
#define LMHOSTSFILE "Q:\\lmhosts"
#define LOGFILEBASE "Q:"
#define SWATDIR "q:\\web\\swat"						// not used on xbox
#define BINDIR "T:"												// not used on xbox
#define SBINDIR "T:"											// not used on xbox
#define SMB_PASSWD_FILE "Q:\\passwd"
#define PRIVATE_DIR "T:"
#define LOCKDIR "T:"
#define PIDDIR "T:"

struct hostent {
        char    * h_name;           /* official name of host */
        char    ** h_aliases;  /* alias list */
        short   h_addrtype;             /* host address type */
        short   h_length;               /* length of address */
        char    ** h_addr_list; /* list of addresses */
#define h_addr  h_addr_list[0]          /* address, for backward compat */
};

typedef struct servent {
		char* s_name;
		char** s_aliases;
		short s_port;
		char* s_proto;
} servent;

typedef struct protoent {
		char* p_name;
		char** p_aliases;
		short p_proto;
} protoent;

#define SO_KEEPALIVE	0x0008

#endif //XBOX_SMB__DEFINES_H