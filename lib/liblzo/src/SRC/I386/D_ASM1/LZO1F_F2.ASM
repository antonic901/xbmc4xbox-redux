; /*** DO NOT EDIT - GENERATED AUTOMATICALLY ***/
; /*** Copyright (C) 1996, 1997 Markus F.X.J. Oberhumer ***/

.386p
.model flat

.code
public _lzo1f_decompress_asm_fast_safe

_lzo1f_decompress_asm_fast_safe:
                push    ebp
                push    edi
                push    esi
                push    ebx
                push    ecx
                push    edx
                sub     esp,00000008H
                cld
                mov     esi,+24H[esp]
                mov     edi,+2cH[esp]
                mov     ebp,00000003H
                lea     eax,-3H[esi]
                add     eax,+28H[esp]
                mov     +4H[esp],eax
                mov     eax,edi
                mov     edx,+30H[esp]
                add     eax,[edx]
                mov     [esp],eax
                lea     esi,+0H[esi]
L3:             xor     eax,eax
                mov     al,[esi]
                inc     esi
                cmp     al,1fH
                ja      M2
                or      al,al
                mov     ecx,eax
                jne     L6
L4:             mov     al,[esi]
                inc     esi
                or      al,al
                jne     L5
                add     ecx,000000ffH
                jmp     L4
L5:             lea     ecx,+1fH[eax+ecx]
L6:             lea     ebx,[edi+ecx]
                cmp     [esp],ebx
                jb      L14
                lea     ebx,[esi+ecx]
                cmp     +4H[esp],ebx
                jb      L13
                mov     al,cl
                shr     ecx,02H
                repe    movsd
                and     al,03H
                je      L7
                mov     ebx,[esi]
                add     esi,eax
                mov     [edi],ebx
                add     edi,eax
L7:             mov     al,[esi]
                inc     esi
M1:             cmp     al,1fH
                jbe     M21
M2:             cmp     al,0dfH
                ja      M3
                mov     ecx,eax
                shr     eax,02H
                lea     edx,-1H[edi]
                and     al,07H
                shr     ecx,05H
                mov     ebx,eax
                mov     al,[esi]
                lea     eax,[ebx+eax*8]
                inc     esi
M5:             sub     edx,eax
                add     ecx,00000002H
                xchg    edx,esi
                cmp     esi,+2cH[esp]
                jb      L15
                lea     ebx,[edi+ecx]
                cmp     [esp],ebx
                jb      L14
                cmp     ecx,00000006H
                jb      L8
                cmp     eax,00000004H
                jb      L8
                mov     al,cl
                shr     ecx,02H
                repe    movsd
                and     al,03H
                mov     cl,al
L8:             repe    movsb
                mov     esi,edx
N1:             mov     cl,-2H[esi]
                and     ecx,00000003H
                je      L3
                mov     eax,[esi]
                add     esi,ecx
                mov     [edi],eax
                add     edi,ecx
                xor     eax,eax
                mov     al,[esi]
                inc     esi
                jmp     M1
M21:            lea     edx,+3H[edi]
                cmp     [esp],edx
                jb      L14
                shr     eax,02H
                lea     edx,-801H[edi]
                mov     ecx,eax
                mov     al,[esi]
                inc     esi
                lea     eax,[ecx+eax*8]
                sub     edx,eax
                cmp     edx,+2cH[esp]
                jb      L15
                mov     eax,[edx]
                mov     [edi],eax
                add     edi,00000003H
                jmp     N1
L9:             mov     al,[esi]
                inc     esi
                or      al,al
                jne     L10
                add     ecx,000000ffH
                jmp     L9
L10:            lea     ecx,+1fH[eax+ecx]
                jmp     M4
                lea     esi,+0H[esi]
M3:             and     al,1fH
                mov     ecx,eax
                je      L9
M4:             mov     edx,edi
                mov     ax,[esi]
                add     esi,00000002H
                shr     eax,02H
                jne     M5
                cmp     ecx,00000001H
                setne   al
                cmp     edi,[esp]
                ja      L14
                mov     edx,+24H[esp]
                add     edx,+28H[esp]
                cmp     esi,edx
                ja      L13
                jb      L12
L11:            sub     edi,+2cH[esp]
                mov     edx,+30H[esp]
                mov     [edx],edi
                neg     eax
                add     esp,00000008H
                pop     edx
                pop     ecx
                pop     ebx
                pop     esi
                pop     edi
                pop     ebp
                ret
                mov     eax,00000001H
                jmp     L11
L12:            mov     eax,00000008H
                jmp     L11
L13:            mov     eax,00000004H
                jmp     L11
L14:            mov     eax,00000005H
                jmp     L11
L15:            mov     eax,00000006H
                jmp     L11
                lea     esi,+0H[esi]

end
