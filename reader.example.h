// Copy to reader.h. Use a read-only MQTT account. Keep the trailing slash.
#define TOPIC "ai-usage/v1/main/usage/"
#define BROKER_URI "mqtts://broker.example.org:8883"
#define BROKER_NAME "broker.example.org"
#define READER_USER "dashboard"
#define PASSWORD "replace-me"
#define CERT "-----BEGIN CERTIFICATE-----\n" \
             "REPLACE_WITH_CA_CERTIFICATE\n" \
             "-----END CERTIFICATE-----\n"
