// Temporary raw MIDI to ALSA sequencer bridge for systems without snd_seq_midi.
#include <alsa/asoundlib.h>
#include <poll.h>
#define CHECK(expr) do { int rc=(expr); if (rc<0) {fprintf(stderr,"%s: %s\n",#expr,snd_strerror(rc));return 1;} } while(0)
int main(void) {
    snd_rawmidi_t *in, *out;
    snd_seq_t *seq;
    snd_midi_event_t *enc, *dec;
    CHECK(snd_rawmidi_open(&in,&out,"hw:MG30,0,0",SND_RAWMIDI_NONBLOCK));
    CHECK(snd_rawmidi_nonblock(out,0));
    CHECK(snd_seq_open(&seq,"default",SND_SEQ_OPEN_DUPLEX,0));
    CHECK(snd_seq_set_client_name(seq,"NUX MG-30"));
    int port=snd_seq_create_simple_port(seq,"NUX MG-30 MIDI 1",
        SND_SEQ_PORT_CAP_READ|SND_SEQ_PORT_CAP_WRITE|SND_SEQ_PORT_CAP_SUBS_READ|SND_SEQ_PORT_CAP_SUBS_WRITE,
        SND_SEQ_PORT_TYPE_MIDI_GENERIC|SND_SEQ_PORT_TYPE_HARDWARE);
    CHECK(port);
    CHECK(snd_midi_event_new(4096,&enc));
    CHECK(snd_midi_event_new(4096,&dec));
    snd_midi_event_no_status(dec,1);
    int nr=snd_rawmidi_poll_descriptors_count(in);
    int ns=snd_seq_poll_descriptors_count(seq,POLLIN);
    CHECK(nr); CHECK(ns);
    struct pollfd fds[nr+ns];
    CHECK(snd_rawmidi_poll_descriptors(in,fds,nr));
    CHECK(snd_seq_poll_descriptors(seq,fds+nr,ns,POLLIN));
    unsigned char buf[65536];
    for (;;) {
        if (poll(fds,nr+ns,-1)<0) return 1;
        for(int i=0;i<nr+ns;i++)
            if(fds[i].revents & (POLLHUP|POLLERR|POLLNVAL)) return 1;
        unsigned short events=0;
        CHECK(snd_rawmidi_poll_descriptors_revents(in,fds,nr,&events));
        int n=(events & POLLIN) ? snd_rawmidi_read(in,buf,sizeof buf) : 0;
        if(n!=-EAGAIN) CHECK(n);
        for(int i=0;i<n;i++) {
            snd_seq_event_t ev;
            snd_seq_ev_clear(&ev);
            int ready=snd_midi_event_encode_byte(enc,buf[i],&ev);
            CHECK(ready);
            if(!ready) continue;
            snd_seq_ev_set_source(&ev,port);
            snd_seq_ev_set_subs(&ev);
            snd_seq_ev_set_direct(&ev);
            CHECK(snd_seq_event_output_direct(seq,&ev));
        }
        while(snd_seq_event_input_pending(seq,1)>0) {
            snd_seq_event_t *ev;
            CHECK(snd_seq_event_input(seq,&ev));
            int bytes=snd_midi_event_decode(dec,buf,sizeof buf,ev);
            if(bytes==-ENOENT) continue;
            CHECK(bytes);
            for(int i=0;i<bytes;) {
                int wrote=snd_rawmidi_write(out,buf+i,bytes-i);
                CHECK(wrote);
                if(!wrote) return 1;
                i+=wrote;
            }
        }
    }
}
