# Exercise only the installer transport. Never download or execute an application.
$ErrorActionPreference = 'Stop'
$path = Join-Path $PSScriptRoot '..\install.ps1'
$ast = [Management.Automation.Language.Parser]::ParseFile($path, [ref]$null, [ref]$null)
$helper = $ast.Find({param($n) $n -is [Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq 'Receive-WcgAsset'}, $true)
Add-Type -AssemblyName System.Net.Http
. ([scriptblock]::Create($helper.Extent.Text))
$listener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0)
$listener.Start()
$file = [IO.Path]::GetTempFileName()
try {
    $port = $listener.LocalEndpoint.Port
    foreach ($case in 'complete','truncated','stalled','headers','slow') {
        $pending = $listener.AcceptTcpClientAsync()
        $request = [powershell]::Create()
        try {
            $null = $request.AddScript('param($code,$url,$file)
                $ErrorActionPreference = "Stop"
                . ([scriptblock]::Create($code))
                Receive-WcgAsset -Uri $url -TimeoutSeconds 2 -OutFile $file
            ').AddArgument($helper.Extent.Text).AddArgument("http://127.0.0.1:$port/").AddArgument($file)
            $task = $request.BeginInvoke()
            if (!$pending.Wait(5000)) { throw "No connection for $case" }
            $peer = $pending.Result
            $socket = $peer.GetStream()
            $socket.ReadTimeout = 3000
            $reader = [IO.StreamReader]::new($socket)
            while ($reader.ReadLine()) {}
            if ($case -ne 'headers') {
                $bytes = [Text.Encoding]::ASCII.GetBytes("HTTP/1.1 200 OK`r`nContent-Length: 4`r`nConnection: close`r`n`r`na")
                $socket.Write($bytes,0,$bytes.Length)
                if ($case -in 'complete','slow') {
                    foreach ($byte in [Text.Encoding]::ASCII.GetBytes('bcd')) {
                        if ($case -eq 'slow') { Start-Sleep -Milliseconds 850 }
                        $socket.WriteByte($byte)
                    }
                }
                if ($case -ne 'stalled') { $peer.Dispose() }
            }
            if (!$task.AsyncWaitHandle.WaitOne(6000)) { throw "Unbounded wait for $case" }
            $failure = $null
            try { $null = $request.EndInvoke($task) } catch { $failure = $_ }
            if ($case -in 'complete','slow') {
                if ($failure) { throw $failure }
                if ([IO.File]::ReadAllText($file) -ne 'abcd') { throw "Wrong content for $case" }
            } elseif (!$failure) { throw "Accepted $case response" }
            Write-Output "PASS $case"
        } finally {
            if ($peer) { $peer.Dispose() }
            $request.Dispose()
        }
    }
} finally {
    $listener.Stop()
    Remove-Item -LiteralPath $file
}
