/*
 * g_geoip.cpp
 *
 * GeoIP country flag support for xmod
 * Based on ET Legacy implementation
 */

#include <bgame/impl.h>
#include "g_geoip.h"
#include "g_local.h"

// GeoIP database handle
GeoIP *gidb = NULL;

// Country names for flag display
const char *country_name[MAX_COUNTRY_NUM] = {
    "N/A",                                    // 0
    "Asia/Pacific Region",                    // 1
    "Europe",                                 // 2
    "Andorra",                                // 3
    "United Arab Emirates",                   // 4
    "Afghanistan",                            // 5
    "Antigua and Barbuda",                    // 6
    "Anguilla",                               // 7
    "Albania",                                // 8
    "Armenia",                                // 9
    "Curacao",                                // 10
    "Angola",                                 // 11
    "Antarctica",                             // 12
    "Argentina",                              // 13
    "American Samoa",                         // 14
    "Austria",                                // 15
    "Australia",                              // 16
    "Aruba",                                  // 17
    "Azerbaijan",                             // 18
    "Bosnia and Herzegovina",                 // 19
    "Barbados",                               // 20
    "Bangladesh",                             // 21
    "Belgium",                                // 22
    "Burkina Faso",                           // 23
    "Bulgaria",                               // 24
    "Bahrain",                                // 25
    "Burundi",                                // 26
    "Benin",                                  // 27
    "Bermuda",                                // 28
    "Brunei Darussalam",                      // 29
    "Bolivia",                                // 30
    "Brazil",                                 // 31
    "Bahamas",                                // 32
    "Bhutan",                                 // 33
    "Bouvet Island",                          // 34
    "Botswana",                               // 35
    "Belarus",                                // 36
    "Belize",                                 // 37
    "Canada",                                 // 38
    "Cocos (Keeling) Islands",                // 39
    "Congo, The Democratic Republic of the",  // 40
    "Central African Republic",               // 41
    "Congo",                                  // 42
    "Switzerland",                            // 43
    "Cote D'Ivoire",                          // 44
    "Cook Islands",                           // 45
    "Chile",                                  // 46
    "Cameroon",                               // 47
    "China",                                  // 48
    "Colombia",                               // 49
    "Costa Rica",                             // 50
    "Cuba",                                   // 51
    "Cape Verde",                             // 52
    "Christmas Island",                       // 53
    "Cyprus",                                 // 54
    "Czech Republic",                         // 55
    "Germany",                                // 56
    "Djibouti",                               // 57
    "Denmark",                                // 58
    "Dominica",                               // 59
    "Dominican Republic",                     // 60
    "Algeria",                                // 61
    "Ecuador",                                // 62
    "Estonia",                                // 63
    "Egypt",                                  // 64
    "Western Sahara",                         // 65
    "Eritrea",                                // 66
    "Spain",                                  // 67
    "Ethiopia",                               // 68
    "Finland",                                // 69
    "Fiji",                                   // 70
    "Falkland Islands (Malvinas)",            // 71
    "Micronesia, Federated States of",        // 72
    "Faroe Islands",                          // 73
    "France",                                 // 74
    "Sint Maarten (Dutch part)",              // 75
    "Gabon",                                  // 76
    "United Kingdom",                         // 77
    "Grenada",                                // 78
    "Georgia",                                // 79
    "French Guiana",                          // 80
    "Ghana",                                  // 81
    "Gibraltar",                              // 82
    "Greenland",                              // 83
    "Gambia",                                 // 84
    "Guinea",                                 // 85
    "Guadeloupe",                             // 86
    "Equatorial Guinea",                      // 87
    "Greece",                                 // 88
    "South Georgia and the South Sandwich Islands",// 89
    "Guatemala",                              // 90
    "Guam",                                   // 91
    "Guinea-Bissau",                          // 92
    "Guyana",                                 // 93
    "Hong Kong",                              // 94
    "Heard Island and McDonald Islands",      // 95
    "Honduras",                               // 96
    "Croatia",                                // 97
    "Haiti",                                  // 98
    "Hungary",                                // 99
    "Indonesia",                              // 100
    "Ireland",                                // 101
    "Israel",                                 // 102
    "India",                                  // 103
    "British Indian Ocean Territory",         // 104
    "Iraq",                                   // 105
    "Iran, Islamic Republic of",              // 106
    "Iceland",                                // 107
    "Italy",                                  // 108
    "Jamaica",                                // 109
    "Jordan",                                 // 110
    "Japan",                                  // 111
    "Kenya",                                  // 112
    "Kyrgyzstan",                             // 113
    "Cambodia",                               // 114
    "Kiribati",                               // 115
    "Comoros",                                // 116
    "Saint Kitts and Nevis",                  // 117
    "Korea, Democratic People's Republic of", // 118
    "Korea, Republic of",                     // 119
    "Kuwait",                                 // 120
    "Cayman Islands",                         // 121
    "Kazakhstan",                             // 122
    "Lao People's Democratic Republic",       // 123
    "Lebanon",                                // 124
    "Saint Lucia",                            // 125
    "Liechtenstein",                          // 126
    "Sri Lanka",                              // 127
    "Liberia",                                // 128
    "Lesotho",                                // 129
    "Lithuania",                              // 130
    "Luxembourg",                             // 131
    "Latvia",                                 // 132
    "Libyan Arab Jamahiriya",                 // 133
    "Morocco",                                // 134
    "Monaco",                                 // 135
    "Moldova, Republic of",                   // 136
    "Madagascar",                             // 137
    "Marshall Islands",                       // 138
    "Macedonia",                              // 139
    "Mali",                                   // 140
    "Myanmar",                                // 141
    "Mongolia",                               // 142
    "Macau",                                  // 143
    "Northern Mariana Islands",               // 144
    "Martinique",                             // 145
    "Mauritania",                             // 146
    "Montserrat",                             // 147
    "Malta",                                  // 148
    "Mauritius",                              // 149
    "Maldives",                               // 150
    "Malawi",                                 // 151
    "Mexico",                                 // 152
    "Malaysia",                               // 153
    "Mozambique",                             // 154
    "Namibia",                                // 155
    "New Caledonia",                          // 156
    "Niger",                                  // 157
    "Norfolk Island",                         // 158
    "Nigeria",                                // 159
    "Nicaragua",                              // 160
    "Netherlands",                            // 161
    "Norway",                                 // 162
    "Nepal",                                  // 163
    "Nauru",                                  // 164
    "Niue",                                   // 165
    "New Zealand",                            // 166
    "Oman",                                   // 167
    "Panama",                                 // 168
    "Peru",                                   // 169
    "French Polynesia",                       // 170
    "Papua New Guinea",                       // 171
    "Philippines",                            // 172
    "Pakistan",                               // 173
    "Poland",                                 // 174
    "Saint Pierre and Miquelon",              // 175
    "Pitcairn Islands",                       // 176
    "Puerto Rico",                            // 177
    "Palestinian Territory",                  // 178
    "Portugal",                               // 179
    "Palau",                                  // 180
    "Paraguay",                               // 181
    "Qatar",                                  // 182
    "Reunion",                                // 183
    "Romania",                                // 184
    "Russian Federation",                     // 185
    "Rwanda",                                 // 186
    "Saudi Arabia",                           // 187
    "Solomon Islands",                        // 188
    "Seychelles",                             // 189
    "Sudan",                                  // 190
    "Sweden",                                 // 191
    "Singapore",                              // 192
    "Saint Helena",                           // 193
    "Slovenia",                               // 194
    "Svalbard and Jan Mayen",                 // 195
    "Slovakia",                               // 196
    "Sierra Leone",                           // 197
    "San Marino",                             // 198
    "Senegal",                                // 199
    "Somalia",                                // 200
    "Suriname",                               // 201
    "Sao Tome and Principe",                  // 202
    "El Salvador",                            // 203
    "Syrian Arab Republic",                   // 204
    "Swaziland",                              // 205
    "Turks and Caicos Islands",               // 206
    "Chad",                                   // 207
    "French Southern Territories",            // 208
    "Togo",                                   // 209
    "Thailand",                               // 210
    "Tajikistan",                             // 211
    "Tokelau",                                // 212
    "Turkmenistan",                           // 213
    "Tunisia",                                // 214
    "Tonga",                                  // 215
    "Timor-Leste",                            // 216
    "Turkey",                                 // 217
    "Trinidad and Tobago",                    // 218
    "Tuvalu",                                 // 219
    "Taiwan",                                 // 220
    "Tanzania, United Republic of",           // 221
    "Ukraine",                                // 222
    "Uganda",                                 // 223
    "United States Minor Outlying Islands",   // 224
    "United States",                          // 225
    "Uruguay",                                // 226
    "Uzbekistan",                             // 227
    "Holy See (Vatican City State)",          // 228
    "Saint Vincent and the Grenadines",       // 229
    "Venezuela",                              // 230
    "Virgin Islands, British",                // 231
    "Virgin Islands, U.S.",                   // 232
    "Vietnam",                                // 233
    "Vanuatu",                                // 234
    "Wallis and Futuna",                      // 235
    "Samoa",                                  // 236
    "Yemen",                                  // 237
    "Mayotte",                                // 238
    "Serbia",                                 // 239
    "South Africa",                           // 240
    "Zambia",                                 // 241
    "Montenegro",                             // 242
    "Zimbabwe",                               // 243
    "Anonymous Proxy",                        // 244
    "Satellite Provider",                     // 245
    "Other",                                  // 246
    "Aland Islands",                          // 247
    "Guernsey",                               // 248
    "Isle of Man",                            // 249
    "Jersey",                                 // 250
    "Saint Barthelemy",                       // 251
    "Saint Martin",                           // 252
    "Bonaire, Sint Eustatius and Saba",       // 253
    "Localhost",                              // 254
    "Unknown"                                 // 255
};

#define GEOIP_COUNTRY_BEGIN 16776960
#define GEOIP_STANDARD      0
#define GEOIP_MEMORY_CACHE  1
#define GEOIP_SEEK_SET      0

/*
=================
GeoIP_addr_to_num

Converts an IP address string to a long integer
=================
*/
unsigned long GeoIP_addr_to_num(const char *addr) {
    unsigned int    c, octet, t;
    unsigned long   ipnum;
    int             i = 3;

    octet = ipnum = 0;
    while ((c = *addr++)) {
        if (c == '.') {
            if (octet > 255) {
                return 0;
            }
            ipnum <<= 8;
            ipnum += octet;
            i--;
            octet = 0;
        } else {
            t = octet;
            octet <<= 3;
            octet += t;
            octet += t;
            c -= '0';
            if (c > 9) {
                return 0;
            }
            octet += c;
        }
    }
    if ((octet > 255) || (i != 0)) {
        return 0;
    }
    ipnum <<= 8;
    return ipnum + octet;
}

/*
=================
GeoIP_seek_record

Binary search in GeoIP database for country code
Requires the database to be loaded into memory cache

GeoIP database is a binary tree where each node is 6 bytes:
- Bytes 0-2: pointer to left child (when IP bit is 0)
- Bytes 3-5: pointer to right child (when IP bit is 1)
=================
*/
unsigned int GeoIP_seek_record(GeoIP *gi, unsigned long ipnum) {
    int             depth;
    unsigned int    x = 0;
    unsigned int    step;
    const unsigned char *buf;

    if (gi == NULL || gi->cache == NULL) {
        return 0;
    }

    for (depth = 31; depth >= 0; depth--) {
        step = 6 * x;

        if (step + 6 > gi->memsize) {
            return 255;
        }

        buf = gi->cache + step;

        if (ipnum & (1 << depth)) {
            // Right branch: read bytes 3-5
            x = (buf[3] << 0) + (buf[4] << 8) + (buf[5] << 16);
        } else {
            // Left branch: read bytes 0-2
            x = (buf[0] << 0) + (buf[1] << 8) + (buf[2] << 16);
        }

        if (x >= GEOIP_COUNTRY_BEGIN) {
            return x - GEOIP_COUNTRY_BEGIN;
        }
    }

    return 255;
}

/*
=================
GeoIP_open

Open and cache the GeoIP database into memory
=================
*/
void GeoIP_open(void) {
    int len;
    fileHandle_t f;

    if (gidb != NULL) {
        return;
    }

    gidb = (GeoIP *)malloc(sizeof(GeoIP));
    if (gidb == NULL) {
        G_Printf("GeoIP: Memory allocation error for GeoIP struct\n");
        return;
    }

    gidb->cache = NULL;
    gidb->memsize = 0;
    gidb->GeoIPDatabase = 0;

    len = trap_FS_FOpenFile("GeoIP.dat", &f, FS_READ);
    if (len < 0) {
        G_Printf("GeoIP: GeoIP.dat not found. Country flags will not be available.\n");
        free(gidb);
        gidb = NULL;
        return;
    }

    gidb->cache = (unsigned char *)malloc((size_t)len);
    if (gidb->cache != NULL) {
        gidb->memsize = (unsigned int)len;
        trap_FS_Read(gidb->cache, len, f);
        trap_FS_FCloseFile(f);
        G_Printf("GeoIP: Loaded GeoIP.dat (%d bytes) into memory.\n", len);
    } else {
        trap_FS_FCloseFile(f);
        G_Printf("GeoIP: Memory allocation error. Country flags will not be available.\n");
        free(gidb);
        gidb = NULL;
    }
}

/*
=================
GeoIP_close

Close and free the GeoIP database
=================
*/
void GeoIP_close(void) {
    if (gidb == NULL) {
        return;
    }

    if (gidb->GeoIPDatabase) {
        trap_FS_FCloseFile(gidb->GeoIPDatabase);
    }
    if (gidb->cache != NULL) {
        free(gidb->cache);
    }
    free(gidb);
    gidb = NULL;
}
