#!/usr/bin/env python3
"""
MIDI Message Sender for macOS
Sends Control Change or Program Change messages to all MIDI devices on all channels.

Usage:
    python3 send_midi_cc.py                         # Interactive mode
    python3 send_midi_cc.py --cc 22 --value 64      # Send CC#22 with value 64
    python3 send_midi_cc.py --pc 5                  # Send Program Change to preset 5
    python3 send_midi_cc.py --cc 22 --value 64 --channel 1  # Send to channel 1 only
    python3 send_midi_cc.py 22 64                   # Send CC#22 with value 64 (positional)
"""

import mido
import sys
import argparse
import time

def list_midi_outputs():
    """List all available MIDI output ports."""
    outputs = mido.get_output_names()
    print("\nAvailable MIDI Output Ports:")
    print("-" * 50)
    for i, port in enumerate(outputs):
        print(f"{i}: {port}")
    print("-" * 50)
    return outputs

def send_cc_to_all(cc_number, cc_value, channel=None):
    """
    Send a MIDI CC message to all devices on all channels or a specific channel.
    
    Args:
        cc_number: Control Change number (0-127)
        cc_value: Control Change value (0-127)
        channel: Specific MIDI channel (1-16), or None for all channels
    """
    outputs = mido.get_output_names()
    
    if not outputs:
        print("ERROR: No MIDI output devices found!")
        return
    
    if channel is not None:
        print(f"\nSending CC#{cc_number} = {cc_value} to all devices on channel {channel}...")
    else:
        print(f"\nSending CC#{cc_number} = {cc_value} to all devices on all channels...")
    print("=" * 60)
    
    for port_name in outputs:
        try:
            with mido.open_output(port_name) as port:
                print(f"\nDevice: {port_name}")
                
                # Send to specific channel or all 16 MIDI channels (0-15)
                channels = [channel - 1] if channel is not None else range(16)
                for ch in channels:
                    msg = mido.Message('control_change', 
                                     control=cc_number, 
                                     value=cc_value, 
                                     channel=ch)
                    port.send(msg)
                    print(f"  Channel {ch + 1:2d}: Sent CC#{cc_number} = {cc_value}")
                    # Small delay to prevent buffer overflow on some MIDI interfaces
                    time.sleep(0.01)
                    
        except Exception as e:
            print(f"  ERROR sending to {port_name}: {e}")
    
    print("\n" + "=" * 60)
    print("Done!")

def send_pc_to_all(program_number, channel=None):
    """
    Send a MIDI Program Change message to all devices on all channels or a specific channel.
    
    Args:
        program_number: Program number (0-127)
        channel: Specific MIDI channel (1-16), or None for all channels
    """
    outputs = mido.get_output_names()
    
    if not outputs:
        print("ERROR: No MIDI output devices found!")
        return
    
    if channel is not None:
        print(f"\nSending Program Change #{program_number} to all devices on channel {channel}...")
    else:
        print(f"\nSending Program Change #{program_number} to all devices on all channels...")
    print("=" * 60)
    
    for port_name in outputs:
        try:
            with mido.open_output(port_name) as port:
                print(f"\nDevice: {port_name}")
                
                # Send to specific channel or all 16 MIDI channels (0-15)
                channels = [channel - 1] if channel is not None else range(16)
                for ch in channels:
                    msg = mido.Message('program_change', 
                                     program=program_number, 
                                     channel=ch)
                    port.send(msg)
                    print(f"  Channel {ch + 1:2d}: Sent PC#{program_number}")
                    # Small delay to prevent buffer overflow on some MIDI interfaces
                    time.sleep(0.01)
                    
        except Exception as e:
            print(f"  ERROR sending to {port_name}: {e}")
    
    print("\n" + "=" * 60)
    print("Done!")

def main():
    # Set up argument parser
    parser = argparse.ArgumentParser(
        description='Send MIDI CC or PC messages to all devices on all channels',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
Examples:
  %(prog)s                         # Interactive mode
  %(prog)s --cc 22 --value 64      # Send CC#22 with value 64 to all channels
  %(prog)s --pc 5                  # Send Program Change to preset 5 on all channels
  %(prog)s --pc 5 --channel 1      # Send Program Change to preset 5 on channel 1 only
  %(prog)s --cc 22 --value 64 --channel 3  # Send CC#22=64 to channel 3 only
  %(prog)s 22 64                   # Send CC#22 with value 64 (positional)
        """
    )
    
    parser.add_argument('cc_number', nargs='?', type=int, metavar='CC_NUMBER',
                        help='Control Change number (0-127)')
    parser.add_argument('cc_value', nargs='?', type=int, metavar='CC_VALUE',
                        help='Control Change value (0-127)')
    parser.add_argument('--cc', type=int, dest='cc_arg', metavar='NUM',
                        help='Control Change number (0-127)')
    parser.add_argument('--value', type=int, dest='value_arg', metavar='VAL',
                        help='Control Change value (0-127)')
    parser.add_argument('--pc', type=int, dest='pc_arg', metavar='PROGRAM',
                        help='Program Change number (0-127)')
    parser.add_argument('--channel', type=int, dest='channel', metavar='CH',
                        help='Specific MIDI channel (1-16), omit to send to all channels')
    
    args = parser.parse_args()
    
    print("=" * 60)
    print("MIDI Message Sender (macOS)")
    print("=" * 60)
    
    # List available ports
    outputs = list_midi_outputs()
    
    if not outputs:
        print("\nERROR: No MIDI output devices found!")
        print("Please connect a MIDI device and try again.")
        sys.exit(1)
    
    # Validate channel if provided
    if args.channel is not None:
        if not 1 <= args.channel <= 16:
            print(f"ERROR: Channel must be between 1 and 16 (got {args.channel})")
            sys.exit(1)
    
    # Check if PC argument was provided
    if args.pc_arg is not None:
        # Validate range
        if not 0 <= args.pc_arg <= 127:
            print(f"ERROR: Program number must be between 0 and 127 (got {args.pc_arg})")
            sys.exit(1)
        
        # Send Program Change
        send_pc_to_all(args.pc_arg, args.channel)
        return
    
    # Determine CC number and value from arguments or prompt
    cc_number = None
    cc_value = None
    
    # Check if positional arguments were provided
    if args.cc_number is not None and args.cc_value is not None:
        cc_number = args.cc_number
        cc_value = args.cc_value
    # Check if named arguments were provided
    elif args.cc_arg is not None and args.value_arg is not None:
        cc_number = args.cc_arg
        cc_value = args.value_arg
    # Mixed arguments check
    elif args.cc_number is not None or args.cc_value is not None or args.cc_arg is not None or args.value_arg is not None:
        print("ERROR: You must provide both CC number and value, or neither for interactive mode.")
        sys.exit(1)
    
    # Interactive mode if no arguments provided
    if cc_number is None or cc_value is None:
        # Ask user what type of message to send
        print("\nSelect message type:")
        print("  1. Control Change (CC)")
        print("  2. Program Change (PC)")
        try:
            msg_type = int(input("> "))
        except ValueError:
            print("ERROR: Invalid input. Please enter 1 or 2.")
            sys.exit(1)
        
        if msg_type == 2:
            # Program Change mode
            print("\nEnter Program number (0-127):")
            try:
                program_number = int(input("> "))
            except ValueError:
                print("ERROR: Invalid input. Please enter a number.")
                sys.exit(1)
            
            if not 0 <= program_number <= 127:
                print(f"ERROR: Program number must be between 0 and 127 (got {program_number})")
                sys.exit(1)
            
            send_pc_to_all(program_number, args.channel)
            return
        elif msg_type == 1:
            # Control Change mode
            print("\nEnter Control Change number (0-127):")
            try:
                cc_number = int(input("> "))
            except ValueError:
                print("ERROR: Invalid input. Please enter a number.")
                sys.exit(1)
            
            print("\nEnter Control Change value (0-127):")
            try:
                cc_value = int(input("> "))
            except ValueError:
                print("ERROR: Invalid input. Please enter a number.")
                sys.exit(1)
        else:
            print("ERROR: Invalid selection. Please enter 1 or 2.")
            sys.exit(1)
    
    # Validate ranges
    if not 0 <= cc_number <= 127:
        print(f"ERROR: CC number must be between 0 and 127 (got {cc_number})")
        sys.exit(1)
    
    if not 0 <= cc_value <= 127:
        print(f"ERROR: CC value must be between 0 and 127 (got {cc_value})")
        sys.exit(1)
    
    # Send the message
    send_cc_to_all(cc_number, cc_value, args.channel)

if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\n\nInterrupted by user. Exiting...")
        sys.exit(0)
