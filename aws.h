
#ifndef AWS_H
#define AWS_H

// WIFI 

const char* WIFI_SSID = "###########";
const char* WIFI_PASSWORD = "############";

// AWS ENDPOINT

const char* AWS_ENDPOINT =
  "paste endpoint here";

// ROOT CA 

const char* AWS_ROOT_CA = R"EOF(
-----BEGIN CERTIFICATE-----
Paste Certificate Here
-----END CERTIFICATE-----
)EOF";

// DEVICE CERTIFICATE 

const char* AWS_CERT = R"EOF(
-----BEGIN CERTIFICATE-----
Paste Certificate
-----END CERTIFICATE-----
)EOF";

// PRIVATE KEY 

const char* AWS_PRIVATE_KEY = R"EOF(
-----BEGIN RSA PRIVATE KEY-----
Paste Private Key
-----END RSA PRIVATE KEY-----

)EOF";

#endif
