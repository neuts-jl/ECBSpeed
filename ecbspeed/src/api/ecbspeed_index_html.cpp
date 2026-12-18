#include "ecbspeed_index_html.h"

const char INDEX_HTML[]  = R"rawliteral(

<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Welcome to ECBSpeed</title>
    <style>
        body {
            font-family: Arial, sans-serif;
            background-color: #1e1e2e;
            color: #cdd6f4;
            margin: 0;
            padding: 20px;
            display: flex;
            justify-content: center;
        }
        .container {
            max-width: 700px;
            background-color: #181825;
            padding: 25px;
            border-radius: 10px;
            box-shadow: 0 4px 15px rgba(0,0,0,0.5);
        }
        h1 {
            color: #89b4fa;
            margin-top: 0;
        }
        h2 {
            color: #f9e2af;
            border-bottom: 1px solid #313244;
            padding-bottom: 5px;
            margin-top: 25px;
        }
        p {
            line-height: 1.6;
        }
        ul {
            list-style-type: none;
            padding: 0;
        }
        li {
            background-color: #313244;
            margin: 10px 0;
            padding: 12px;
            border-radius: 6px;
        }
        a {
            color: #89b4fa;
            text-decoration: none;
            font-weight: bold;
        }
        a:hover {
            text-decoration: underline;
        }
        .code {
            background-color: #11111b;
            color: #a6e3a1;
            padding: 2px 6px;
            border-radius: 4px;
            font-family: monospace;
        }
        .cmd-list {
            list-style-type: none;
            padding: 0;
            margin: 10px 0 0 0;
        }
        .cmd-list li {
            background: none;
            padding: 4px 0;
            margin: 4px 0;
        }
        .cmd-list .code {
            display: inline-block;
            margin-top: 4px;
            word-break: break-all;
        }
        .footer {
            margin-top: 30px;
            font-size: 0.9em;
            color: #a6adc8;
            border-top: 1px solid #313244;
            padding-top: 15px;
        }
    </style>
</head>
<body>

<div class="container">
    <h1>Welcome to ECBSpeed</h1>
    <p>Your embedded microcontroller system is up and running, ready to use.</p>

    <h2>Available Services</h2>
    <ul>
        <li>
            <strong>Main Web Page (Port 80):</strong><br>
            This is the page you are currently viewing. It serves as the homepage and user interface for your system.
        </li>
        <li>
            <strong>Web IDE (Port 8080):</strong><br>
            <a id="ide-link" href="#" target="_blank">Access the IDE (Port 8080)</a><br>
            A browser-accessible development environment to edit scripts, test code live, and manage your microcontroller.
        </li>
        <li>
            <strong>WebDAV Server (Port 88) only ESP32 :</strong><br>
            Mount the internal filesystem as a network drive:
            <ul class="cmd-list">
                <li>
                    <strong>Windows:</strong><br>
                    <span class="code" id="webdav-win">net use W: http://HOST:88</span>
                </li>
                <li>
                    <strong>Linux (davfs2):</strong><br>
                    <span class="code" id="webdav-linux">sudo mount -t davfs http://HOST:88 /mnt/webdav</span>
                </li>
            </ul>
        </li>
    </ul>

    <h2>Customization & Configuration</h2>
    <p>ECBSpeed is fully configurable using its internal Lua scripts:</p>
    <ul>
        <li><span class="code">autoconnect.lua</span>: Manages network configuration and connection establishment at startup.</li>
        <li><span class="code">init.lua</span>: Main initialization script executed at system startup to load services and tasks.</li>
        <li><span class="code">/www/index.html</span>: The file for this homepage, which you can freely customize to suit your needs.</li>
    </ul>

    <h2>Documentation</h2>
    <p>
        To learn more about features, available APIs, and code examples, check out the official documentation:<br>
        <a href="https://www.neuts.fr/ECBSpeed" target="_blank">https://www.neuts.fr/ECBSpeed</a>
    </p>
    <p>
        Lua Resources:<br>
        &bull; <a href="https://www.lua.org/" target="_blank">Official Lua Website</a><br>
        &bull; <a href="https://www.lua.org/docs.html" target="_blank">Official Lua Documentation</a>
    </p>

    <div class="footer">
        ECBSpeed System &bull; Embedded Ready
    </div>
</div>

<script>
    (function () {
        var host = window.location.hostname;

        document.getElementById('ide-link').href = 'http://' + host + ':8080';

        document.getElementById('webdav-win').textContent =
            'net use W: http://' + host + ':88';

        document.getElementById('webdav-linux').textContent =
            'sudo mount -t davfs http://' + host + ':88 /mnt/webdav';
    })();
</script>

</body>
</html>
)rawliteral";