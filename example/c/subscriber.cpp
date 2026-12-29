#include "../hello.hpp"

#include <stdio.h>

int main() {
    int result{1};
    dds_DomainParticipantFactory* factory{dds_DomainParticipantFactory_get_instance()};
    dds_DomainParticipant* participant{nullptr};
    dds_TypeSupport* support{nullptr};
    const char* name{nullptr};
    dds_Topic* topic{nullptr};
    dds_Subscriber* subscriber{nullptr};
    dds_DataReader* reader{nullptr};
    dds_DataSeq* samples{nullptr};
    dds_SampleInfoSeq* infos{nullptr};
    dds_DataReaderQos qos{dds_DATAREADER_QOS_DEFAULT};
    const dds_Time_t delay{0, 100000000};

    if (!factory) {
        fprintf(stderr, "Getting the participant factory failed\n");
        return 1;
    }

    participant = dds_DomainParticipantFactory_create_participant(
        factory, hello::domain, &dds_PARTICIPANT_QOS_DEFAULT, nullptr, 0);
    if (!participant) {
        fprintf(stderr, "Creating the participant failed\n");
        goto cleanup;
    }

    support = dds::static_reflection::type_support<hello::Message>{}.handle();
    if (!support) {
        fprintf(stderr, "Creating TypeSupport failed\n");
        goto cleanup;
    }
    name = dds_TypeSupport_get_type_name(support);
    if (!name || dds_TypeSupport_register_type(support, participant, name) != dds_RETCODE_OK) {
        fprintf(stderr, "Registering the type failed\n");
        goto cleanup;
    }

    topic = dds_DomainParticipant_create_topic(
        participant, hello::topic, name, &dds_TOPIC_QOS_DEFAULT, nullptr, 0);
    if (!topic) {
        fprintf(stderr, "Creating the topic failed\n");
        goto cleanup;
    }

    subscriber = dds_DomainParticipant_create_subscriber(
        participant, &dds_SUBSCRIBER_QOS_DEFAULT, nullptr, 0);
    if (!subscriber) {
        fprintf(stderr, "Creating the subscriber failed\n");
        goto cleanup;
    }

    qos.reliability.kind = dds_RELIABLE_RELIABILITY_QOS;
    reader = dds_Subscriber_create_datareader(subscriber, topic, &qos, nullptr, 0);
    if (!reader) {
        fprintf(stderr, "Creating the reader failed\n");
        goto cleanup;
    }

    samples = dds_DataSeq_create(1);
    infos = dds_SampleInfoSeq_create(1);
    if (!samples || !infos) {
        fprintf(stderr, "Creating the sample sequences failed\n");
        goto cleanup;
    }

    for (int attempt{0}; attempt < hello::timeout * 10; ++attempt) {
        const dds_ReturnCode_t code{dds_DataReader_take(reader, samples, infos, 1,
            dds_ANY_SAMPLE_STATE, dds_ANY_VIEW_STATE, dds_ANY_INSTANCE_STATE)};
        if (code == dds_RETCODE_NO_DATA) {
            dds_Time_sleep(&delay);
            continue;
        }
        if (code != dds_RETCODE_OK) {
            fprintf(stderr, "Taking the sample failed\n");
            goto cleanup;
        }

        const dds_SampleInfo* info{dds_SampleInfoSeq_get(infos, 0)};
        const bool received{info && info->valid_data};
        if (received) {
            const auto* message{static_cast<const hello::Message*>(dds_DataSeq_get(samples, 0))};
            printf("Received %d: %s\n", message->id, message->text);
        }

        if (dds_DataReader_return_loan(reader, samples, infos) != dds_RETCODE_OK) {
            fprintf(stderr, "Returning the sample loan failed\n");
            goto cleanup;
        }
        if (received) {
            result = 0;
            goto cleanup;
        }
    }

    fprintf(stderr, "Timed out waiting for a sample\n");

cleanup:
    if (samples) {
        dds_DataSeq_delete(samples);
    }
    if (infos) {
        dds_SampleInfoSeq_delete(infos);
    }
    dds_DomainParticipantFactory_shutdown();
    return result;
}
