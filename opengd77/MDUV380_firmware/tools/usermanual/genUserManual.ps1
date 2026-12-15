# Generates application/include/user_interface/userManualText.h from kilavuz_tr.txt.
#
# The manual is written as ordinary UTF-8 Turkish so it can be edited like any
# text. This turns it into what the firmware needs: lines wrapped at word
# boundaries to fit the small font beside the scroll bar, and the Turkish letters
# replaced by the codes the built-in font uses for them (the same ones turkish.h
# uses). A C hex escape swallows every hex digit that follows it, so the string is
# split wherever an escape is followed by one - doing that by hand across a few
# hundred lines is how mistakes get in, which is why this exists.
#
# Source format:
#   (kilavuz_tr.txt, kilavuz_en.txt and kilavuz_es.txt)
#   @@ Name        starts a topic; Name is the list entry and page title (<= 16)
#   - text         a bullet, wrapped with a hanging indent
#   (blank)        a blank line on screen
#   anything else  a paragraph, wrapped
#
# Usage: powershell -ExecutionPolicy Bypass -File genUserManual.ps1

param(
	[string]$Out = (Join-Path $PSScriptRoot '..\..\application\include\user_interface\userManualText.h')
)

$ErrorActionPreference = 'Stop'
$Width   = 25   # characters per line: 6px font, leaving room for the scroll bar
$NameMax = 16   # list entries and titles share a 17-byte buffer

# The text is packed with byte pairs: every byte value a language does not use
# stands for two others, which may be such codes themselves. It comes to about
# 60% of its size, and a line still unpacks on its own, so the viewer needs one
# line of RAM and no more. C# because PowerShell takes minutes over it.
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
public class UmPack
{
	public byte[][] Lines;
	public byte[] Pairs = new byte[512]; // [code * 2]: 0 = an ordinary character

	public UmPack(byte[][] src)
	{
		bool[] used = new bool[256];
		Lines = new byte[src.Length][];
		for (int i = 0; i < src.Length; i++)
		{
			Lines[i] = (byte[]) src[i].Clone();
			foreach (byte b in src[i]) used[b] = true;
		}
		for (int code = 1; code < 256; code++)
		{
			if (used[code]) continue;
			int[] count = new int[65536];
			foreach (byte[] l in Lines)
				for (int i = 0; (i + 1) < l.Length; i++) count[(l[i] << 8) | l[i + 1]]++;
			int best = 0;
			for (int i = 1; i < 65536; i++) if (count[i] > count[best]) best = i;
			if (count[best] < 4) break;
			byte a = (byte) (best >> 8), z = (byte) best;
			Pairs[code * 2] = a;
			Pairs[(code * 2) + 1] = z;
			for (int n = 0; n < Lines.Length; n++)
			{
				List<byte> o = new List<byte>();
				byte[] l = Lines[n];
				for (int i = 0; i < l.Length; i++)
				{
					if (((i + 1) < l.Length) && (l[i] == a) && (l[i + 1] == z)) { o.Add((byte) code); i++; }
					else o.Add(l[i]);
				}
				Lines[n] = o.ToArray();
			}
		}
		for (int n = 0; n < src.Length; n++) // the same steps as umLine() in menuUserManual.c
		{
			List<byte> o = new List<byte>();
			Stack<byte> st = new Stack<byte>();
			foreach (byte b in Lines[n])
			{
				st.Push(b);
				while (st.Count > 0)
				{
					byte c = st.Pop();
					if (Pairs[c * 2] != 0) { st.Push(Pairs[(c * 2) + 1]); st.Push(Pairs[c * 2]); }
					else o.Add(c);
				}
			}
			if (o.Count != src[n].Length) throw new Exception("pack: line " + n);
			for (int i = 0; i < o.Count; i++) if (o[i] != src[n][i]) throw new Exception("pack: line " + n);
		}
	}
}
'@

function ConvertTo-CLiteral([string]$s)
{
	$sb = New-Object System.Text.StringBuilder
	$prevEsc = $false

	foreach ($ch in $s.ToCharArray())
	{
		$code = [int]$ch
		$esc = $null

		switch ($code)
		{
			0x0131 { $esc = '93' }  # i (dotless)
			0x0130 { $esc = '94' }  # I (dotted)
			0x015E { $esc = '95' }  # S cedilla
			0x015F { $esc = '96' }  # s cedilla
			0x011F { $esc = '98' }  # g breve
			0x00C7 { $esc = 'C7' }  # C cedilla
			0x00E7 { $esc = 'E7' }  # c cedilla
			0x00D6 { $esc = 'D6' }  # O umlaut
			0x00F6 { $esc = 'F6' }  # o umlaut
			0x00DC { $esc = 'DC' }  # U umlaut
			0x00FC { $esc = 'FC' }  # u umlaut
			0x00E4 { $esc = 'E4' }  # a umlaut (German)
			0x00C4 { $esc = 'C4' }  # A umlaut
			0x00DF { $esc = 'DF' }  # sharp s / eszett
			# Spanish: these sit at their Latin-1 places in the font. The inverted
			# question and exclamation marks do not exist there (0xBF is an empty
			# slot, 0xA1 is u-ring), so the text is written without them.
			0x00E1 { $esc = 'E1' }  # a acute
			0x00E9 { $esc = 'E9' }  # e acute
			0x00ED { $esc = 'ED' }  # i acute
			0x00F3 { $esc = 'F3' }  # o acute
			0x00FA { $esc = 'FA' }  # u acute
			0x00F1 { $esc = 'F1' }  # n tilde
			0x00C1 { $esc = 'C1' }  # A acute
			0x00C9 { $esc = 'C9' }  # E acute
			0x00CD { $esc = 'CD' }  # I acute
			0x00D3 { $esc = 'D3' }  # O acute
			0x00DA { $esc = 'DA' }  # U acute
			0x00D1 { $esc = 'D1' }  # N tilde
			# Russian: Windows-1251, drawn from the Cyrillic fonts while the radio
			# is in Russian (HX8353E_charset_cyrillic.h).
			0x0401 { $esc = 'A8' }  # Yo
			0x0451 { $esc = 'B8' }  # yo
		}

		# French and Portuguese: the rest of Latin-1's letters sit at their own places in the font too.
		# The font has no AE/ae, thorn, multiply or divide signs (0xC6, 0xE6, 0xDE, 0xFE, 0xD7, 0xF7).
		if ((-not $esc) -and ($code -ge 0x00C0) -and ($code -le 0x00FF) -and (@(0xC6, 0xE6, 0xDE, 0xFE, 0xD7, 0xF7) -notcontains $code))
		{
			$esc = '{0:X2}' -f $code
		}

		if (($code -ge 0x0410) -and ($code -le 0x044F))
		{
			$esc = '{0:X2}' -f ($code - 0x0410 + 0xC0)  # A..ya
		}

		if ($esc)
		{
			[void]$sb.Append('\x' + $esc)
			$prevEsc = $true
			continue
		}

		if (($code -lt 0x20) -or ($code -gt 0x7E))
		{
			throw ("Desteklenmeyen karakter U+{0:X4} '{1}' (buyuk G-breve fontta yok) satir: {2}" -f $code, $ch, $s)
		}

		if ($prevEsc -and ($ch -match '[0-9A-Fa-f]'))
		{
			[void]$sb.Append('""')
		}

		if ($ch -eq '"')     { [void]$sb.Append('\"') }
		elseif ($ch -eq '\') { [void]$sb.Append('\\') }
		else                 { [void]$sb.Append($ch) }

		$prevEsc = $false
	}

	return ('"' + $sb.ToString() + '"')
}

# The bytes the radio sees for a line: the C literal above, read back.
function ConvertTo-FontBytes([string]$s)
{
	$lit = (ConvertTo-CLiteral $s)
	$lit = $lit.Substring(1, $lit.Length - 2).Replace('""', '')
	$out = New-Object System.Collections.Generic.List[byte]
	for ($i = 0; $i -lt $lit.Length; $i++)
	{
		if ($lit[$i] -eq '\')
		{
			if ($lit[$i + 1] -ceq 'x') { $out.Add([Convert]::ToByte($lit.Substring($i + 2, 2), 16)); $i += 3 }
			else                       { $out.Add([byte]$lit[$i + 1]); $i++ }
		}
		else { $out.Add([byte]$lit[$i]) }
	}
	return ,$out.ToArray()
}

# A byte table as C, 24 to a row.
function Add-Bytes([System.Text.StringBuilder]$sb, [byte[]]$bytes)
{
	[void]$sb.AppendLine('{')
	for ($i = 0; $i -lt $bytes.Length; $i += 24)
	{
		$row = $bytes[$i..([Math]::Min($i + 23, $bytes.Length - 1))]
		[void]$sb.AppendLine(('	{0},' -f (($row | ForEach-Object { '0x{0:X2}' -f $_ }) -join ',')))
	}
	[void]$sb.AppendLine('};')
	[void]$sb.AppendLine('')
}

function Get-Wrapped([string]$text, [string]$p1, [string]$p2)
{
	$out = New-Object System.Collections.Generic.List[string]
	$line = ''
	$prefix = $p1

	foreach ($w in ($text -split ' '))
	{
		if ($w -eq '') { continue }

		$avail = $Width - $prefix.Length

		# A word longer than a whole line is cut, rather than left to overflow.
		while ($w.Length -gt $avail)
		{
			if ($line -ne '')
			{
				$out.Add($prefix + $line)
				$line = ''
				$prefix = $p2
				$avail = $Width - $prefix.Length
			}
			$out.Add($prefix + $w.Substring(0, $avail))
			$w = $w.Substring($avail)
			$prefix = $p2
			$avail = $Width - $prefix.Length
		}

		if ($line -eq '')
		{
			$line = $w
		}
		elseif (($line.Length + 1 + $w.Length) -le $avail)
		{
			$line = $line + ' ' + $w
		}
		else
		{
			$out.Add($prefix + $line)
			$prefix = $p2
			$line = $w
		}
	}

	if ($line -ne '')
	{
		$out.Add($prefix + $line)
	}

	return ,$out
}

function Read-Topics([string]$path)
{
	$raw = [System.IO.File]::ReadAllText($path, [System.Text.Encoding]::UTF8)
	$topics = New-Object System.Collections.Generic.List[object]
	$cur = $null

	foreach ($sl in ($raw -split "`r?`n"))
	{
		$t = $sl.TrimEnd()

		if ($t.StartsWith('@@ '))
		{
			$cur = [pscustomobject]@{ Name = $t.Substring(3).Trim(); Lines = (New-Object System.Collections.Generic.List[string]) }
			$topics.Add($cur)
			continue
		}

		if ($null -eq $cur) { continue }

		if ($t -eq '')
		{
			# One blank line at most, and none at the very top of a topic.
			if (($cur.Lines.Count -gt 0) -and ($cur.Lines[$cur.Lines.Count - 1] -ne ''))
			{
				$cur.Lines.Add('')
			}
			continue
		}

		if ($t.StartsWith('- '))
		{
			foreach ($l in (Get-Wrapped $t.Substring(2) '- ' '  ')) { $cur.Lines.Add($l) }
		}
		else
		{
			foreach ($l in (Get-Wrapped $t '' '')) { $cur.Lines.Add($l) }
		}
	}

	# Drop trailing blank lines, and check the limits the screen imposes.
	foreach ($tp in $topics)
	{
		while (($tp.Lines.Count -gt 0) -and ($tp.Lines[$tp.Lines.Count - 1] -eq ''))
		{
			$tp.Lines.RemoveAt($tp.Lines.Count - 1)
		}
		if ($tp.Name.Length -gt $NameMax) { throw ("Konu adi {0} karakterden uzun: {1}" -f $NameMax, $tp.Name) }
		foreach ($l in $tp.Lines)
		{
			if ($l.Length -gt $Width) { throw ("Satir {0} karakteri asiyor: {1}" -f $Width, $l) }
		}
	}

	return ,$topics
}

# One language's arrays, named with its suffix: umLinesTR / umTopicsTR /
# UM_TOPIC_COUNT_TR and so on. The viewer picks a set by the radio's language.
function Add-Language([System.Text.StringBuilder]$sb, $topics, [string]$sfx)
{
	$lineCount = 0
	foreach ($tp in $topics) { $lineCount += $tp.Lines.Count }

	[void]$sb.AppendLine(('#define UM_LINE_COUNT_{0}  {1}' -f $sfx, $lineCount))
	[void]$sb.AppendLine(('#define UM_TOPIC_COUNT_{0} {1}' -f $sfx, $topics.Count))
	[void]$sb.AppendLine('')

	# All the lines of a language as one packed block (see UmPack above), each
	# ending in a NUL, with a table of where each starts. In .hiconst, the flash
	# after the codec (see STM32F405VGTX_FLASH.ld). The text is readable in the
	# .txt files; here it is bytes.
	$raw = New-Object System.Collections.Generic.List[byte[]]
	$first = 0
	$index = New-Object System.Collections.Generic.List[string]
	foreach ($tp in $topics)
	{
		foreach ($l in $tp.Lines) { $raw.Add((ConvertTo-FontBytes $l)) }
		$index.Add(('	{{ {0}, {1}, {2} }},' -f (ConvertTo-CLiteral $tp.Name), $first, $tp.Lines.Count))
		$first += $tp.Lines.Count
	}

	$pack = [UmPack]::new($raw.ToArray())
	$bytes = New-Object System.Collections.Generic.List[byte]
	$offsets = New-Object System.Collections.Generic.List[int]
	foreach ($l in $pack.Lines)
	{
		$offsets.Add($bytes.Count)
		$bytes.AddRange($l)
		$bytes.Add(0)
	}

	if ($bytes.Count -gt 65535) { throw ("{0} metni 64 KB'i asiyor, offset tablosu uint16_t" -f $sfx) }

	[void]$sb.AppendLine(('static const uint8_t umText{0}[] __attribute__((section(".hiconst"))) =' -f $sfx))
	Add-Bytes $sb $bytes.ToArray()
	[void]$sb.AppendLine(('static const uint8_t umPair{0}[512] __attribute__((section(".hiconst"))) =' -f $sfx))
	Add-Bytes $sb $pack.Pairs
	[void]$sb.AppendLine(('static const uint16_t umOffs{0}[UM_LINE_COUNT_{0}] __attribute__((section(".hiconst"))) =' -f $sfx))
	[void]$sb.AppendLine('{')
	for ($i = 0; $i -lt $offsets.Count; $i += 12)
	{
		$chunk = $offsets.GetRange($i, [Math]::Min(12, $offsets.Count - $i))
		[void]$sb.AppendLine(('	{0},' -f ($chunk -join ', ')))
	}
	[void]$sb.AppendLine('};')
	[void]$sb.AppendLine('')
	[void]$sb.AppendLine(('static const umTopic_t umTopics{0}[UM_TOPIC_COUNT_{0}] =' -f $sfx))
	[void]$sb.AppendLine('{')
	foreach ($e in $index) { [void]$sb.AppendLine($e) }
	[void]$sb.AppendLine('};')
	[void]$sb.AppendLine('')

	"{0}: {1} konu, {2} satir, {3} bayt" -f $sfx, $topics.Count, $lineCount, $bytes.Count
}

$langs = @(
	@{ Sfx = 'TR'; Src = (Join-Path $PSScriptRoot 'kilavuz_tr.txt') },
	@{ Sfx = 'EN'; Src = (Join-Path $PSScriptRoot 'kilavuz_en.txt') },
	@{ Sfx = 'ES'; Src = (Join-Path $PSScriptRoot 'kilavuz_es.txt') },
	@{ Sfx = 'RU'; Src = (Join-Path $PSScriptRoot 'kilavuz_ru.txt') },
	@{ Sfx = 'DE'; Src = (Join-Path $PSScriptRoot 'kilavuz_de.txt') },
	@{ Sfx = 'FR'; Src = (Join-Path $PSScriptRoot 'kilavuz_fr.txt') },
	@{ Sfx = 'PT'; Src = (Join-Path $PSScriptRoot 'kilavuz_pt.txt') }
)

$sb = New-Object System.Text.StringBuilder
[void]$sb.AppendLine('// Auto-generated by tools/usermanual/genUserManual.ps1 from kilavuz_tr.txt,')
[void]$sb.AppendLine('// kilavuz_en.txt and kilavuz_es.txt. Do not edit by hand: change the .txt files')
[void]$sb.AppendLine('// and run the script.')
[void]$sb.AppendLine('#ifndef _USER_MANUAL_TEXT_H_')
[void]$sb.AppendLine('#define _USER_MANUAL_TEXT_H_')
[void]$sb.AppendLine('')
[void]$sb.AppendLine('#include <stdint.h>')
[void]$sb.AppendLine('')
[void]$sb.AppendLine(('#define UM_LINE_CHARS {0}' -f $Width))
[void]$sb.AppendLine('')
[void]$sb.AppendLine('typedef struct')
[void]$sb.AppendLine('{')
[void]$sb.AppendLine('	const char *name;  // list entry and page title')
[void]$sb.AppendLine('	uint16_t    first; // index of the topic''s first line in the lines array')
[void]$sb.AppendLine('	uint16_t    count; // number of lines')
[void]$sb.AppendLine('} umTopic_t;')
[void]$sb.AppendLine('')

foreach ($lg in $langs)
{
	Add-Language $sb (Read-Topics $lg.Src) $lg.Sfx
}

[void]$sb.AppendLine('#endif')

[System.IO.File]::WriteAllText((Resolve-Path (Split-Path $Out -Parent)).Path + '\' + (Split-Path $Out -Leaf), $sb.ToString(), [System.Text.Encoding]::ASCII)
