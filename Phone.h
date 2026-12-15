// Petit serveur Wi-Fi : page d'association et reception des prises du telephone.
#pragma once
#include <mutex>

class PhoneServer : private juce::Thread
{
public:
    std::function<void(std::vector<float>&&)> onTake;   // appele depuis le thread reseau
    juce::String downloadUrl, pageUrl;   // appli Android (secours) et page web

    PhoneServer() : juce::Thread("Chantonne telephone") {}
    ~PhoneServer() override { stop(); }

    static juce::File codeFile()
    {
        return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("Chantonne").getChildFile("code.txt");
    }

    bool start()
    {
        if (isThreadRunning()) return true;
        code = codeFile().loadFileAsString().trim();
        if (code.length() != 8)
        {
            juce::Random random(juce::Random::getSystemRandom().nextInt64());
            code = juce::String(10000000 + random.nextInt(90000000));
            codeFile().getParentDirectory().createDirectory();
            codeFile().replaceWithText(code);
        }
        for (int p = 47810; p < 47820; ++p)
        {
            listener = std::make_unique<juce::StreamingSocket>();
            if (listener->createListener(p)) { port = p; startThread(); return true; }
        }
        listener.reset();
        return false;
    }

    void stop()
    {
        signalThreadShouldExit();
        if (listener) listener->close();
        stopThread(3000);
    }

    bool running() const { return isThreadRunning(); }

    juce::String webUrl(const juce::String& ip) const
    {
        return pageUrl + "#h=" + ip + "&p=" + juce::String(port) + "&c=" + code;
    }

    static juce::StringArray addresses()
    {
        juce::Array<juce::IPAddress> all;
        juce::IPAddress::findAllAddresses(all);
        juce::StringArray home, other;
        for (auto& a : all)
        {
            const auto s = a.toString();
            if (s.startsWith("127.") || s.startsWith("169.254.") || s.startsWith("0.")) continue;
            (s.startsWith("192.168.") ? home : other).add(s);
        }
        home.addArray(other);
        return home;
    }

    juce::String pairUrl(const juce::String& ip) const
    {
        return "http://" + ip + ":" + juce::String(port) + "/p?c=" + code;
    }

private:
    void run() override
    {
        while (! threadShouldExit())
        {
            if (listener->waitUntilReady(true, 200) != 1) continue;
            std::unique_ptr<juce::StreamingSocket> client(listener->waitForNextConnection());
            if (client != nullptr) serve(*client);
        }
    }

    bool readSome(juce::StreamingSocket& s, void* dest, int max, int& got)
    {
        for (int waited = 0; waited < 8000 && ! threadShouldExit(); waited += 200)
        {
            const int ready = s.waitUntilReady(true, 200);
            if (ready < 0) return false;
            if (ready == 0) continue;
            got = s.read(dest, max, false);
            return got > 0;
        }
        return false;
    }

    static void reply(juce::StreamingSocket& s, const char* status, const juce::String& body)
    {
        const auto text = juce::String("HTTP/1.1 ") + status
            + "\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\nContent-Length: "
            + juce::String((int) body.getNumBytesAsUTF8()) + "\r\n\r\n" + body;
        s.write(text.toRawUTF8(), (int) text.getNumBytesAsUTF8());
    }

    void serve(juce::StreamingSocket& s)
    {
        std::string head;
        char c = 0;
        int got = 0;
        while (head.size() < 4096 && head.find("\r\n\r\n") == std::string::npos)
        {
            if (! readSome(s, &c, 1, got)) return;
            head += c;
        }
        const juce::String header(head);
        const auto first = header.upToFirstOccurrenceOf("\r\n", false, false);
        const auto method = first.upToFirstOccurrenceOf(" ", false, false);
        const auto path = first.fromFirstOccurrenceOf(" ", false, false).upToFirstOccurrenceOf(" ", false, false);

        if (! path.endsWith("?c=" + code)) { reply(s, "403 Forbidden", "Code incorrect"); return; }

        // Onglet relais : recoit le son de la page web (HTTPS) et le depose ici.
        if (method == "GET" && path.startsWith("/relay?"))
        {
            const auto origin = pageUrl.upToFirstOccurrenceOf("://", true, false)
                              + pageUrl.fromFirstOccurrenceOf("://", false, false).upToFirstOccurrenceOf("/", false, false);
            reply(s, "200 OK",
                "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'><title>Chantonne</title>"
                "<body style='font-family:sans-serif;background:#14052e;color:#fff;text-align:center;padding:48px;font-size:22px'>"
                "<p id=m>Envoi au PC&hellip;</p><script>"
                "var o='" + origin + "',m=document.getElementById('m');"
                "if(!window.opener)m.textContent='Ouvre cet envoi depuis la page Chantonne.';"
                "addEventListener('message',function(e){"
                "if(e.source!==window.opener||e.origin!==o||!(e.data instanceof ArrayBuffer))return;"
                "fetch('/take?c=" + code + "',{method:'POST',body:e.data}).then(function(r){"
                "m.textContent=r.ok?'Prise envoy\u00e9e !':'Refus\u00e9e par le PC';"
                "window.opener.postMessage(r.ok?'sent':'error',o);if(r.ok)setTimeout(function(){close()},900);})"
                ".catch(function(){m.textContent='PC introuvable';window.opener.postMessage('error',o);});});"
                "if(window.opener)window.opener.postMessage('ready',o);</script>");
            return;
        }

        if (method == "GET" && path.startsWith("/p?"))
        {
            const auto host = header.fromFirstOccurrenceOf("Host:", false, true)
                                    .upToFirstOccurrenceOf("\r\n", false, false).trim()
                                    .upToFirstOccurrenceOf(":", false, false)
                                    .retainCharacters("0123456789.");
            const auto link = "chantonne://pair?h=" + host + "&p=" + juce::String(port) + "&c=" + code;
            reply(s, "200 OK",
                "<!doctype html><meta name=viewport content='width=device-width'><title>Chantonne</title>"
                "<body style='font-family:sans-serif;background:#14052e;color:#fff;text-align:center;padding:32px'>"
                "<h1>Chantonne</h1><p><a style='display:block;padding:20px;border-radius:14px;background:#ff2fa8;color:#fff' href='"
                + link + "'>Associer l'application</a></p><p><a style='color:#23e6ff' href='" + downloadUrl
                + "'>Pas encore install&eacute;e ? T&eacute;l&eacute;charger</a></p>");
            return;
        }

        if (method == "POST" && path.startsWith("/take?"))
        {
            const int length = header.fromFirstOccurrenceOf("Content-Length:", false, true).getIntValue();
            if (length <= 0 || length > 44100 * 2 * 121) { reply(s, "413 Too Large", "Prise trop longue"); return; }
            std::vector<uint8_t> data((size_t) length);
            for (int done = 0; done < length; done += got)
                if (! readSome(s, data.data() + done, juce::jmin(16384, length - done), got)) return;

            std::vector<float> audio((size_t) length / 2);   // 16 bits mono, 44100 Hz
            for (size_t i = 0; i < audio.size(); ++i)
                audio[i] = (float) (int16_t) (data[2 * i] | (data[2 * i + 1] << 8)) / 32768.0f;
            if (onTake) onTake(std::move(audio));
            reply(s, "200 OK", "ok");
            return;
        }
        reply(s, "404 Not Found", "");
    }

    std::unique_ptr<juce::StreamingSocket> listener;
    juce::String code;
    int port = 47810;
};
