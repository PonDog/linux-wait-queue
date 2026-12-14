# Preserve equality across rows without publishing kernel addresses.
# Keep this filter downstream of the verifier's internal pointer checks.
{
    line = $0
    output = ""
    while (match(line, /0[xX][[:xdigit:]]+/)) {
        ptr = substr(line, RSTART, RLENGTH)
        if (!(ptr in labels))
            labels[ptr] = sprintf("addr-%03d", ++count)
        output = output substr(line, 1, RSTART - 1) labels[ptr]
        line = substr(line, RSTART + RLENGTH)
    }
    print output line
    fflush()
}
